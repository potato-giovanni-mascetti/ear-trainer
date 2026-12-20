#include "DatabaseViewer.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

#include <sqlite3.h>   // SQLITE_INTEGER etc., the storage type codes
#include <spdlog/spdlog.h>

namespace {

// Marks the viewer's own queries, so the SQL history can hide them. SQLite
// keeps comments in the statement text the history records.
constexpr const char* VIEWER_TAG = "/* db-viewer */ ";

// Longest text shown in a cell; longer values are cut, with the full text on hover.
constexpr size_t MAX_CELL_CHARS = 80;

// Bytes of a BLOB previewed as hex.
constexpr int BLOB_PREVIEW_BYTES = 8;

// ImGui's limit on table columns (IMGUI_TABLE_MAX_COLUMNS, in imgui_internal.h).
constexpr int MAX_COLUMNS = 512;

// The number in s[pos, pos + len), all digits; -1 if any isn't one.
int parseDigits(const std::string& s, size_t pos, size_t len)
{
	int n = 0;
	for (size_t i = pos; i < pos + len; i++) {
		if (s[i] < '0' || s[i] > '9')
			return -1;
		n = n * 10 + (s[i] - '0');
	}
	return n;
}

// "name" with any " doubled: safe to put a table name into SQL.
std::string quoteIdentifier(const std::string& name)
{
	std::string out = "\"";
	for (char c : name) {
		if (c == '"')
			out += '"';
		out += c;
	}
	out += '"';
	return out;
}

// For "2026-12-18T00:12:44Z" (UTC, as ResultsStore writes times), the same
// moment in local time, "2026-12-17 19:12:44". False for any other text.
bool utcIsoToLocal(const std::string& s, std::string& local_out)
{
	if (s.size() != 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T'
	    || s[13] != ':' || s[16] != ':' || s[19] != 'Z')
		return false;

	const int year = parseDigits(s, 0, 4), month = parseDigits(s, 5, 2), day = parseDigits(s, 8, 2);
	const int hour = parseDigits(s, 11, 2), minute = parseDigits(s, 14, 2), second = parseDigits(s, 17, 2);
	if (year < 0 || month < 1 || month > 12 || day < 1 || day > 31
	    || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60)
		return false;

	std::tm tm{};
	tm.tm_year = year - 1900;
	tm.tm_mon = month - 1;
	tm.tm_mday = day;
	tm.tm_hour = hour;
	tm.tm_min = minute;
	tm.tm_sec = second;

#if defined(_WIN32)
	const std::time_t t = _mkgmtime(&tm);
#else
	const std::time_t t = timegm(&tm);
#endif
	if (t == static_cast<std::time_t>(-1))
		return false;

	std::tm local{};
#if defined(_WIN32)
	localtime_s(&local, &t);
#else
	localtime_r(&t, &local);
#endif
	char buf[32];
	std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &local);
	local_out = buf;
	return true;
}

// Current local time as "HH:MM:SS".
std::string localTimeNow()
{
	const std::time_t t = std::time(nullptr);
	std::tm tm{};
#if defined(_WIN32)
	localtime_s(&tm, &t);
#else
	localtime_r(&t, &tm);
#endif
	char buf[16];
	std::strftime(buf, sizeof(buf), "%H:%M:%S", &tm);
	return buf;
}

// Text shown right-aligned in the current table cell.
void textRightAligned(const char* text)
{
	const float width = ImGui::CalcTextSize(text).x;
	const float avail = ImGui::GetContentRegionAvail().x;
	if (avail > width)
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - width);
	ImGui::TextUnformatted(text);
}

}


DatabaseViewerWindow::DatabaseViewerWindow(ResultsStore* store)
	: m_store(store)
{
	if (m_store == nullptr)
		return;
	refreshTableNames();
	if (!m_table_names.empty())
		loadTable(m_table_names.front());
}


void DatabaseViewerWindow::refreshTableNames()
{
	m_table_names.clear();
	try {
		SQLite::Statement q(m_store->database(), std::string(VIEWER_TAG) +
			"SELECT name FROM sqlite_schema "
			"WHERE type = 'table' AND name NOT LIKE 'sqlite_%' ORDER BY name");
		while (q.executeStep())
			m_table_names.push_back(q.getColumn(0).getString());
	}
	catch (const SQLite::Exception& e) {
		m_error = std::string("Could not list tables: ") + e.what();
	}
}


DatabaseViewerWindow::Cell DatabaseViewerWindow::makeCell(const SQLite::Column& value)
{
	Cell c;
	switch (value.getType()) {

	case SQLITE_NULL:
		c.kind = CellKind::Null;
		c.text = "NULL";
		break;

	case SQLITE_INTEGER:
		c.kind = CellKind::Integer;
		c.text = std::to_string(value.getInt64());
		break;

	case SQLITE_FLOAT: {
		c.kind = CellKind::Real;
		char buf[64];
		std::snprintf(buf, sizeof(buf), "%.6g", value.getDouble());
		c.text = buf;
		std::snprintf(buf, sizeof(buf), "%.17g", value.getDouble());
		if (c.text != buf)
			c.tooltip = buf; // full precision
		break;
	}

	case SQLITE_TEXT: {
		const std::string s = value.getString();
		std::string local;
		if (utcIsoToLocal(s, local)) {
			c.kind = CellKind::Timestamp;
			c.text = local;
			c.tooltip = s + " (UTC)";
		}
		else {
			c.kind = CellKind::Text;
			// One line per cell: show line breaks and tabs as spaces.
			std::string flat = s;
			std::replace_if(flat.begin(), flat.end(),
			                [](char ch) { return ch == '\n' || ch == '\r' || ch == '\t'; }, ' ');
			if (flat.size() > MAX_CELL_CHARS) {
				c.text = flat.substr(0, MAX_CELL_CHARS) + "...";
				c.tooltip = s;
			}
			else {
				c.text = flat;
				if (flat != s)
					c.tooltip = s;
			}
		}
		break;
	}

	case SQLITE_BLOB: {
		c.kind = CellKind::Blob;
		const int size = value.getBytes();
		const auto* bytes = static_cast<const unsigned char*>(value.getBlob());
		std::string hex;
		char buf[4];
		for (int i = 0; i < size && i < BLOB_PREVIEW_BYTES; i++) {
			std::snprintf(buf, sizeof(buf), "%02x", bytes[i]);
			hex += buf;
		}
		c.text = "<blob " + std::to_string(size) + " B> " + hex + (size > BLOB_PREVIEW_BYTES ? "..." : "");
		break;
	}
	}
	return c;
}


void DatabaseViewerWindow::loadTable(const std::string& name)
{
	const bool same_table = (name == m_selected_table);
	const size_t old_row_count = m_rows.size();

	m_selected_table = name;
	m_columns.clear();
	m_rows.clear();
	m_rows_truncated = false;
	m_error.clear();
	m_loaded_at = localTimeNow();

	// Taken before reading, so a change made while reading still counts as
	// new. (Everything runs on the main thread, so none can happen anyway.)
	m_loaded_version = m_store->tableVersion(name);

	try {
		// One row more than shown, to know whether there are more.
		SQLite::Statement q(m_store->database(), std::string(VIEWER_TAG) +
			"SELECT * FROM " + quoteIdentifier(name) + " LIMIT " + std::to_string(MAX_ROWS + 1));

		const int n = q.getColumnCount();
		for (int i = 0; i < n; i++) {
			Column col;
			col.name = q.getColumnName(i);
			if (const char* type = q.getColumnDeclaredType(i))
				col.declared_type = type;
			m_columns.push_back(std::move(col));
		}

		while (q.executeStep()) {
			if (static_cast<int>(m_rows.size()) == MAX_ROWS) {
				m_rows_truncated = true;
				break;
			}
			std::vector<Cell> row;
			row.reserve(n);
			for (int i = 0; i < n; i++)
				row.push_back(makeCell(q.getColumn(i)));
			m_rows.push_back(std::move(row));
		}
	}
	catch (const SQLite::Exception& e) {
		m_error = "Could not read " + name + ": " + e.what();
		spdlog::warn("database viewer: {}", m_error);
	}

	// Rows were added to the table being watched: show them.
	if (same_table && m_follow_new_rows && m_rows.size() > old_row_count)
		m_scroll_to_bottom = true;
}


void DatabaseViewerWindow::draw(bool* open)
{
	// A floating window. Size and position are only set the first time; after
	// that ImGui remembers where the user put it (in imgui.ini).
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float em = ImGui::GetFontSize();
	ImGui::SetNextWindowSize(ImVec2(em * 40.0f, em * 28.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
	                               viewport->WorkPos.y + viewport->WorkSize.y * 0.5f),
	                        ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSizeConstraints(ImVec2(em * 20.0f, em * 14.0f), ImVec2(FLT_MAX, FLT_MAX));

	// Collapsed: nothing to draw or keep up to date.
	if (!ImGui::Begin("Database Viewer", open)) {
		ImGui::End();
		return;
	}

	if (m_store == nullptr) {
		ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
		                   "The history database couldn't be opened (see the log), so there is nothing to show.");
		ImGui::End();
		return;
	}

	// Live updates: one integer comparison per frame; the table is reloaded
	// only when its rows changed, and at most once per frame however many
	// rows a statement touched.
	if (m_auto_refresh && !m_selected_table.empty()
	    && m_store->tableVersion(m_selected_table) != m_loaded_version)
		loadTable(m_selected_table);

	displayTablePicker();

	// The table takes what's left above the SQL history.
	const float history_height = std::max(ImGui::GetContentRegionAvail().y * 0.35f,
	                                      8 * ImGui::GetTextLineHeightWithSpacing());
	displayTable(ImGui::GetContentRegionAvail().y - history_height);

	displaySqlHistory();

	ImGui::End();
}


void DatabaseViewerWindow::displayTablePicker()
{
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
	const char* preview = m_selected_table.empty() ? "(no table)" : m_selected_table.c_str();
	if (ImGui::BeginCombo("Table", preview)) {
		// Re-read the table list each time the dropdown opens.
		if (!m_picker_was_open)
			refreshTableNames();
		m_picker_was_open = true;

		for (const std::string& name : m_table_names) {
			const bool selected = (name == m_selected_table);
			// Picking a table (even the current one) reloads its rows.
			if (ImGui::Selectable(name.c_str(), selected))
				loadTable(name);
			if (selected)
				ImGui::SetItemDefaultFocus();
		}
		if (m_table_names.empty())
			ImGui::TextDisabled("No tables");
		ImGui::EndCombo();
	}
	else {
		m_picker_was_open = false;
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(m_selected_table.empty());
	if (ImGui::Button("Refresh"))
		loadTable(m_selected_table);
	ImGui::EndDisabled();

	ImGui::Checkbox("Auto-refresh", &m_auto_refresh);
	ImGui::SetItemTooltip("Reload the table whenever its rows change");
	ImGui::SameLine();
	ImGui::Checkbox("Follow new rows", &m_follow_new_rows);
	ImGui::SetItemTooltip("Scroll to the bottom when rows are added");

	if (!m_selected_table.empty() && m_error.empty()) {
		ImGui::SameLine();
		if (m_rows_truncated)
			ImGui::TextDisabled("first %d rows, loaded %s", MAX_ROWS, m_loaded_at.c_str());
		else
			ImGui::TextDisabled("%d row%s, loaded %s", static_cast<int>(m_rows.size()),
			                    m_rows.size() == 1 ? "" : "s", m_loaded_at.c_str());
	}

	if (!m_error.empty())
		ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", m_error.c_str());
}


void DatabaseViewerWindow::displayTable(float height)
{
	const int ncols = static_cast<int>(m_columns.size());
	if (ncols == 0) {
		ImGui::Dummy(ImVec2(0.0f, height));
		return;
	}
	if (ncols > MAX_COLUMNS) {
		ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Too many columns to show (%d)", ncols);
		ImGui::Dummy(ImVec2(0.0f, height));
		return;
	}

	const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg
		| ImGuiTableFlags_Resizable | ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable
		| ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit;

	// One id per table: each table gets column widths fitting its own data,
	// and reloading the same table keeps its scroll position and widths.
	ImGui::PushID(m_selected_table.c_str());
	if (ImGui::BeginTable("rows", ncols, flags, ImVec2(0.0f, height))) {
		ImGui::TableSetupScrollFreeze(0, 1); // header row stays visible
		for (const Column& col : m_columns)
			ImGui::TableSetupColumn(col.name.c_str());

		// Header, with each column's declared type on hover.
		ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
		for (int i = 0; i < ncols; i++) {
			if (!ImGui::TableSetColumnIndex(i))
				continue;
			ImGui::TableHeader(m_columns[i].name.c_str());
			if (!m_columns[i].declared_type.empty())
				ImGui::SetItemTooltip("%s", m_columns[i].declared_type.c_str());
		}

		// Only the rows on screen are drawn.
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_rows.size()));
		while (clipper.Step()) {
			for (int r = clipper.DisplayStart; r < clipper.DisplayEnd; r++) {
				ImGui::TableNextRow();
				for (int i = 0; i < ncols; i++) {
					if (!ImGui::TableSetColumnIndex(i))
						continue;
					const Cell& cell = m_rows[r][i];
					switch (cell.kind) {
					case CellKind::Null:
						ImGui::TextDisabled("NULL");
						break;
					case CellKind::Integer:
					case CellKind::Real:
						textRightAligned(cell.text.c_str());
						break;
					case CellKind::Timestamp:
						ImGui::TextColored(ImVec4(0.55f, 0.8f, 1.0f, 1.0f), "%s", cell.text.c_str());
						break;
					case CellKind::Blob:
						ImGui::TextColored(ImVec4(0.85f, 0.7f, 1.0f, 1.0f), "%s", cell.text.c_str());
						break;
					case CellKind::Text:
						ImGui::TextUnformatted(cell.text.c_str());
						break;
					}
					if (!cell.tooltip.empty())
						ImGui::SetItemTooltip("%s", cell.tooltip.c_str());
				}
			}
		}

		// After the clipper the cursor is below the last row: scroll there.
		if (m_scroll_to_bottom) {
			ImGui::SetScrollHereY(1.0f);
			m_scroll_to_bottom = false;
		}
		ImGui::EndTable();
	}
	ImGui::PopID();
}


namespace {

bool isViewerQuery(const SqlLogEntry& e)
{
	static const size_t tag_len = std::char_traits<char>::length(VIEWER_TAG);
	return e.sql.compare(0, tag_len, VIEWER_TAG) == 0;
}

}


void DatabaseViewerWindow::rebuildHistoryRows()
{
	const std::deque<SqlLogEntry>& log = m_store->sqlLog();
	m_history_rows.clear();
	for (size_t i = 0; i < log.size(); i++) {
		if (!m_show_viewer_queries && isViewerQuery(log[i]))
			continue;
		if (!m_history_filter.PassFilter(log[i].one_line.c_str()))
			continue;
		m_history_rows.push_back(static_cast<int>(i));
	}
	m_history_seen_total = m_store->sqlLogTotal();
	m_history_seen_size = log.size();
	m_history_dirty = false;
}


void DatabaseViewerWindow::displaySqlHistory()
{
	const std::deque<SqlLogEntry>& log = m_store->sqlLog();

	ImGui::SeparatorText("SQL history (this session)");

	if (m_history_filter.Draw("Filter", ImGui::GetFontSize() * 12.0f))
		m_history_dirty = true;
	ImGui::SameLine();
	if (ImGui::Checkbox("Viewer's queries", &m_show_viewer_queries))
		m_history_dirty = true;
	ImGui::SetItemTooltip("Include the SELECTs this window runs to show tables");
	ImGui::SameLine();
	ImGui::Checkbox("Auto-scroll", &m_autoscroll);
	ImGui::SameLine();
	if (ImGui::Button("Clear")) {
		m_store->clearSqlLog();
		m_history_dirty = true;
	}

	// Re-filter only when something changed, not every frame.
	const bool new_entries = m_store->sqlLogTotal() != m_history_seen_total;
	if (m_history_dirty || new_entries || log.size() != m_history_seen_size)
		rebuildHistoryRows();

	if (ImGui::BeginChild("sql_history", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders,
	                      ImGuiWindowFlags_HorizontalScrollbar)) {
		// One line per statement, so only the visible ones need drawing.
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_history_rows.size()));
		while (clipper.Step()) {
			for (int r = clipper.DisplayStart; r < clipper.DisplayEnd; r++) {
				const SqlLogEntry& e = log[m_history_rows[r]];
				const bool from_viewer = isViewerQuery(e);

				ImGui::PushID(r);
				ImGui::TextDisabled("%s", e.time.c_str());
				ImGui::SameLine();
				if (from_viewer)
					ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				ImGui::TextUnformatted(e.one_line.c_str());
				if (from_viewer)
					ImGui::PopStyleColor();
				if (ImGui::IsItemHovered()) {
					// The full statement, line breaks included.
					ImGui::SetTooltip("%s\n\n(click to copy)", e.sql.c_str());
					if (ImGui::IsItemClicked())
						ImGui::SetClipboardText(e.sql.c_str());
				}
				ImGui::PopID();
			}
		}

		// Follow new statements as they come in.
		if (m_autoscroll && new_entries)
			ImGui::SetScrollHereY(1.0f);
	}
	ImGui::EndChild();
}

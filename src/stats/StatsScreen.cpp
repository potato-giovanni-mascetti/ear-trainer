#include "stats/StatsScreen.h"

#include <algorithm>
#include <cstdio>

#include <spdlog/spdlog.h>

namespace {

// Bar color for a fraction correct: red at 0, yellow around 0.5, green at 1.
ImVec4 colorForFraction(double f)
{
	const float t = static_cast<float>(std::clamp(f, 0.0, 1.0));
	const ImVec4 red(0.80f, 0.25f, 0.25f, 1.0f);
	const ImVec4 yellow(0.85f, 0.70f, 0.20f, 1.0f);
	const ImVec4 green(0.25f, 0.70f, 0.30f, 1.0f);
	const ImVec4& a = t < 0.5f ? red : yellow;
	const ImVec4& b = t < 0.5f ? yellow : green;
	const float u = t < 0.5f ? t * 2.0f : (t - 0.5f) * 2.0f;
	return ImVec4(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u, 1.0f);
}

// Text right-aligned in the current table cell.
void textRightAligned(const char* text)
{
	const float width = ImGui::CalcTextSize(text).x;
	const float avail = ImGui::GetContentRegionAvail().x;
	if (avail > width)
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - width);
	ImGui::TextUnformatted(text);
}

}


StatsScreen::StatsScreen(ResultsStore* store, const char* game_id, const char* title, const char* answer_label)
	: m_store(store), m_game_id(game_id), m_title(title), m_answer_label(answer_label)
{
}


void StatsScreen::reload()
{
	m_loaded = true;
	m_loaded_version = m_store->tableVersion("answers");
	m_error.clear();
	m_rows.clear();

	try {
		m_stats = m_store->gameStats(m_game_id);
	}
	catch (const SQLite::Exception& e) {
		m_stats = GameStats{};
		m_error = std::string("Could not read stats: ") + e.what();
		spdlog::error("{} stats: {}", m_game_id, e.what());
	}

	// gameStats() returns best first: that order is the rank.
	for (size_t i = 0; i < m_stats.per_answer.size(); i++)
		m_rows.push_back({ static_cast<int>(i) + 1, m_stats.per_answer[i] });
	m_needs_sort = true;
}


void StatsScreen::sortRows(const ImGuiTableSortSpecs* specs)
{
	if (specs == nullptr || specs->SpecsCount == 0)
		return;
	const ImGuiTableColumnSortSpecs& s = specs->Specs[0];
	const bool ascending = (s.SortDirection == ImGuiSortDirection_Ascending);

	// Compare on the clicked column; ties keep rank order.
	auto key_less = [&](const Row& a, const Row& b) -> bool {
		switch (s.ColumnUserID) {
		case COL_ANSWER:  return a.stats.answer < b.stats.answer;
		case COL_PERCENT: return a.stats.fractionCorrect() < b.stats.fractionCorrect();
		case COL_ASKED:   return a.stats.asked < b.stats.asked;
		case COL_TIME:    return a.stats.avg_response_ms < b.stats.avg_response_ms;
		case COL_RANK:
		default:          return a.rank < b.rank;
		}
	};
	std::stable_sort(m_rows.begin(), m_rows.end(), [&](const Row& a, const Row& b) {
		if (key_less(a, b)) return ascending;
		if (key_less(b, a)) return !ascending;
		return a.rank < b.rank;
	});
}


void StatsScreen::onWindowUpdate()
{
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::Begin(m_title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
		// Full-screen background: clicking it mustn't cover floating tool windows.
		| ImGuiWindowFlags_NoBringToFrontOnFocus);

	if (m_store == nullptr) {
		ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
		                   "The history database couldn't be opened (see the log), so there are no stats.");
		ImGui::End();
		return;
	}

	// Recompute on first show and whenever answers were saved since.
	if (!m_loaded || m_store->tableVersion("answers") != m_loaded_version)
		reload();

	if (!m_error.empty())
		ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", m_error.c_str());

	if (m_stats.answered == 0) {
		ImGui::TextDisabled("No games played yet. Finish a game and your stats show up here.");
		ImGui::End();
		return;
	}

	displaySummary();
	ImGui::Spacing();
	displayTable();

	ImGui::End();
}


void StatsScreen::displaySummary()
{
	const double overall = static_cast<double>(m_stats.correct) / m_stats.answered;

	ImGui::Text("%d game%s played, %d question%s answered",
	            m_stats.sessions, m_stats.sessions == 1 ? "" : "s",
	            m_stats.answered, m_stats.answered == 1 ? "" : "s");

	ImGui::TextUnformatted("Right on the first guess:");
	ImGui::SameLine();
	char label[32];
	std::snprintf(label, sizeof(label), "%.0f%%", overall * 100.0);
	ImGui::PushStyleColor(ImGuiCol_PlotHistogram, colorForFraction(overall));
	ImGui::ProgressBar(static_cast<float>(overall), ImVec2(ImGui::GetFontSize() * 12.0f, 0.0f), label);
	ImGui::PopStyleColor();
}


void StatsScreen::displayTable()
{
	const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg
		| ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable
		| ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit;

	if (!ImGui::BeginTable("answer_stats", COL_COUNT, flags))
		return;

	const float em = ImGui::GetFontSize();
	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableSetupColumn("Rank", ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortAscending, 0.0f, COL_RANK);
	ImGui::TableSetupColumn(m_answer_label, ImGuiTableColumnFlags_PreferSortAscending, 0.0f, COL_ANSWER);
	ImGui::TableSetupColumn("Correct", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_PreferSortDescending, 0.0f, COL_PERCENT);
	ImGui::TableSetupColumn("Right / Asked", ImGuiTableColumnFlags_PreferSortDescending, 0.0f, COL_ASKED);
	ImGui::TableSetupColumn("Avg time", ImGuiTableColumnFlags_PreferSortAscending, 0.0f, COL_TIME);
	ImGui::TableSetupColumn("Most confused with", ImGuiTableColumnFlags_NoSort, em * 10.0f, COL_CONFUSED);
	ImGui::TableHeadersRow();

	// Sort when the user clicks a header, or after a reload.
	if (ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs()) {
		if (specs->SpecsDirty || m_needs_sort) {
			sortRows(specs);
			specs->SpecsDirty = false;
			m_needs_sort = false;
		}
	}

	for (const Row& row : m_rows) {
		const AnswerStats& a = row.stats;
		const bool few_tries = a.asked < MIN_RELIABLE_ATTEMPTS;
		const double f = a.fractionCorrect();
		char buf[64];

		ImGui::TableNextRow();
		ImGui::PushID(row.rank);
		if (few_tries)
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));

		ImGui::TableSetColumnIndex(COL_RANK);
		std::snprintf(buf, sizeof(buf), "%d", row.rank);
		textRightAligned(buf);

		ImGui::TableSetColumnIndex(COL_ANSWER);
		ImGui::TextUnformatted(a.answer.c_str());
		if (few_tries)
			ImGui::SetItemTooltip("Only asked %d time%s so far: not enough to rank it reliably",
			                      a.asked, a.asked == 1 ? "" : "s");

		ImGui::TableSetColumnIndex(COL_PERCENT);
		std::snprintf(buf, sizeof(buf), "%.0f%%", f * 100.0);
		ImGui::PushStyleColor(ImGuiCol_PlotHistogram, colorForFraction(f));
		ImGui::ProgressBar(static_cast<float>(f), ImVec2(-FLT_MIN, 0.0f), buf);
		ImGui::PopStyleColor();

		ImGui::TableSetColumnIndex(COL_ASKED);
		std::snprintf(buf, sizeof(buf), "%d / %d", a.correct, a.asked);
		textRightAligned(buf);

		ImGui::TableSetColumnIndex(COL_TIME);
		std::snprintf(buf, sizeof(buf), "%.1f s", a.avg_response_ms / 1000.0);
		textRightAligned(buf);

		ImGui::TableSetColumnIndex(COL_CONFUSED);
		if (a.most_confused_with.empty()) {
			ImGui::TextDisabled("-");
		}
		else {
			ImGui::Text("%s (%dx)", a.most_confused_with.c_str(), a.confused_count);
			ImGui::SetItemTooltip("Your first guess was %s %d of the %d times %s was the answer",
			                      a.most_confused_with.c_str(), a.confused_count, a.asked, a.answer.c_str());
		}

		if (few_tries)
			ImGui::PopStyleColor();
		ImGui::PopID();
	}

	ImGui::EndTable();
}

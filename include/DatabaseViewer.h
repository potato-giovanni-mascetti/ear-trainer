#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "imgui.h"

#include "ResultsStore.h"

// A floating tool window for browsing the history database, drawn on top of
// the current game so the data can be watched while playing:
//   - a dropdown to pick a table (the table list is re-read each time it opens),
//   - the picked table's rows, each value formatted by its type, reloaded
//     automatically when the table changes,
//   - the SQL run on the database during this program session.
class DatabaseViewerWindow {
public:

	// store may be nullptr (database couldn't be opened): the window says so.
	explicit DatabaseViewerWindow(ResultsStore* store);

	// Call every frame while the window is shown. Clears *open when the user
	// closes the window.
	void draw(bool* open);

private:

	// Most rows loaded from one table; the rest are left out (with a note).
	static constexpr int MAX_ROWS = 10000;

	// How a value is shown, from its SQLite storage type.
	enum class CellKind { Null, Integer, Real, Text, Timestamp, Blob };

	struct Cell {
		CellKind kind = CellKind::Null;
		std::string text;      // what's shown in the cell
		std::string tooltip;   // shown on hover when the cell isn't the full value
	};

	struct Column {
		std::string name;
		std::string declared_type; // as written in CREATE TABLE, may be empty
	};

	void refreshTableNames();
	void loadTable(const std::string& name);
	static Cell makeCell(const SQLite::Column& value);

	void displayTablePicker();
	void displayTable(float height);
	void displaySqlHistory();

	// Which sqlLog() entries pass the history filters, in order.
	void rebuildHistoryRows();

	ResultsStore* m_store;

	// Table picker
	std::vector<std::string> m_table_names;
	std::string m_selected_table;
	bool m_picker_was_open = false;

	// Loaded table
	std::vector<Column> m_columns;
	std::vector<std::vector<Cell>> m_rows;
	bool m_rows_truncated = false;
	std::string m_error;
	std::string m_loaded_at;            // local time of the last load, "HH:MM:SS"

	// Live updates: the store's tableVersion() when the rows were loaded. A
	// different value means rows changed since, so reload.
	uint64_t m_loaded_version = 0;
	bool m_auto_refresh = true;
	bool m_follow_new_rows = true;      // scroll to the bottom when rows are added
	bool m_scroll_to_bottom = false;    // do that on the next draw

	// SQL history
	ImGuiTextFilter m_history_filter;
	bool m_show_viewer_queries = true;
	bool m_autoscroll = true;
	std::vector<int> m_history_rows;    // indices into sqlLog() that pass the filters
	bool m_history_dirty = true;        // filters changed: rebuild m_history_rows
	uint64_t m_history_seen_total = 0;  // sqlLogTotal() when m_history_rows was built
	size_t m_history_seen_size = 0;     // sqlLog().size() then
};

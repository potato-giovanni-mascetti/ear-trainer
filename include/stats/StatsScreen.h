#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "imgui.h"

#include "EarTrainerWindow.h"
#include "ResultsStore.h"

// Stats for one game: every answer (interval, note or chord) ranked from best
// to worst identified, with % right on the first guess, times asked, average
// response time and the answer it's most often mistaken for.
//
// Recomputed only when saved answers change (ResultsStore::tableVersion), so
// it stays current if a game finishes while it's shown, without querying the
// database every frame.
class StatsScreen : public EarTrainerWindow {
public:

	// game_id: a GameIds value. title: shown at the top, e.g. "Interval Stats".
	// answer_label: the answer column's header, e.g. "Interval".
	// store may be nullptr (database couldn't be opened): the screen says so.
	StatsScreen(ResultsStore* store, const char* game_id, const char* title, const char* answer_label);

	void onWindowUpdate() override;

private:

	// Answers asked fewer times than this are shown dimmed: too few tries for
	// their % to mean much.
	static constexpr int MIN_RELIABLE_ATTEMPTS = 5;

	// Table columns, also the ids ImGui reports in its sort specs.
	enum Column { COL_RANK, COL_ANSWER, COL_PERCENT, COL_ASKED, COL_TIME, COL_CONFUSED, COL_COUNT };

	struct Row {
		int rank;            // 1 = best identified
		AnswerStats stats;
	};

	void reload();
	void sortRows(const ImGuiTableSortSpecs* specs);

	void displaySummary();
	void displayTable();

	ResultsStore* m_store;
	const char* m_game_id;
	const char* m_title;
	const char* m_answer_label;

	GameStats m_stats;
	std::vector<Row> m_rows;            // m_stats.per_answer, in the table's current sort order
	std::string m_error;

	bool m_loaded = false;
	uint64_t m_loaded_version = 0;      // tableVersion("answers") when last loaded
	bool m_needs_sort = false;          // rows reloaded: apply the table's sort again
};


// One screen type per game: MainWindowManager keeps one screen per C++ type.
class IntervalStatsScreen : public StatsScreen {
public:
	explicit IntervalStatsScreen(ResultsStore* store)
		: StatsScreen(store, GameIds::INTERVAL, "Interval Stats", "Interval") {}
};

class NoteStatsScreen : public StatsScreen {
public:
	explicit NoteStatsScreen(ResultsStore* store)
		: StatsScreen(store, GameIds::NOTE, "Note Stats", "Note") {}
};

class ChordStatsScreen : public StatsScreen {
public:
	explicit ChordStatsScreen(ResultsStore* store)
		: StatsScreen(store, GameIds::CHORD, "Chord Stats", "Chord") {}
};

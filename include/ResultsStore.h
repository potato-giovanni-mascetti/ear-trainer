#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <SQLiteCpp/SQLiteCpp.h>

// Game ids: how each game is named in the database (sessions.game). Saved
// rows use them, so never change one; add new ones for new games.
namespace GameIds {
	inline constexpr const char* INTERVAL = "interval";
	inline constexpr const char* NOTE     = "note";
	inline constexpr const char* CHORD    = "chord";
}

struct QuizAnswer {
	int question_num = 0;
	std::string correct_answer;
	std::string first_guess;
	bool correct = false;
	std::vector<int> notes;
	int response_ms = 0;
};

struct QuizSession {
	std::string game;
	std::chrono::system_clock::time_point started_at;
	std::chrono::system_clock::time_point ended_at;
	bool completed = false;
	int questions_planned = 0;
	std::vector<QuizAnswer> answers;
};

struct AnswerStats {
	std::string answer;
	int asked = 0;
	int correct = 0;
	double avg_response_ms = 0;
	std::string most_confused_with;
	int confused_count = 0;

	double fractionCorrect() const { return asked > 0 ? static_cast<double>(correct) / asked : 0.0; }
};

struct GameStats {
	int sessions = 0;
	int answered = 0;
	int correct = 0;
	std::vector<AnswerStats> per_answer;
};

struct SqlLogEntry {
	std::string time;
	std::string sql;
	std::string one_line;
};

// Changing the schema: bump CURRENT_SCHEMA_VERSION and add a step to
// migrate(). Never edit an existing step: users' databases already ran it.
class ResultsStore {
public:

	// Throws SQLite::Exception. The folder must exist.
	explicit ResultsStore(const std::filesystem::path& db_file);
	~ResultsStore();

	// Not copyable or movable: SQLite's trace and update callbacks hold `this`.
	ResultsStore(const ResultsStore&) = delete;
	ResultsStore& operator=(const ResultsStore&) = delete;

	bool saveQuizSession(const QuizSession& session);

	// Throws SQLite::Exception if the database can't be read.
	GameStats gameStats(std::string_view game);

	int sessionCount();

	bool deleteAllSavedData();


	SQLite::Database& database() { return m_db; }

	const std::deque<SqlLogEntry>& sqlLog() const { return m_sql_log; }

	uint64_t sqlLogTotal() const { return m_sql_log_total; }

	void clearSqlLog() { m_sql_log.clear(); }

	// tableVersion() misses (SQLite limitation): schema changes (CREATE, ALTER,
	// DROP), DELETE without WHERE, and WITHOUT ROWID tables.
	uint64_t tableVersion(std::string_view table) const;

private:

	static constexpr int CURRENT_SCHEMA_VERSION = 1;
	static constexpr size_t MAX_SQL_LOG_ENTRIES = 2000;

	void migrate();

	static int onSqlTrace(unsigned type, void* self, void* stmt, void* sql);

	static void onRowChange(void* self, int op, const char* db_name, const char* table, long long rowid);

	SQLite::Database m_db;

	std::deque<SqlLogEntry> m_sql_log;
	uint64_t m_sql_log_total = 0;

	std::map<std::string, uint64_t, std::less<>> m_table_versions;
};

#include "ResultsStore.h"

#include <cstdio>
#include <ctime>
#include <string>

#include <sqlite3.h>
#include <spdlog/spdlog.h>

namespace {

std::string toIsoUtc(std::chrono::system_clock::time_point tp)
{
	std::time_t t = std::chrono::system_clock::to_time_t(tp);
	std::tm tm{};
#if defined(_WIN32)
	gmtime_s(&tm, &t);
#else
	gmtime_r(&t, &tm);
#endif
	char buf[32];
	std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
	return buf;
}

std::string joinNotes(const std::vector<int>& notes)
{
	std::string s;
	for (int n : notes) {
		if (!s.empty())
			s += ' ';
		s += std::to_string(n);
	}
	return s;
}

std::string localTimeWithMs()
{
	const auto now = std::chrono::system_clock::now();
	const std::time_t t = std::chrono::system_clock::to_time_t(now);
	const int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
		now.time_since_epoch()).count() % 1000);
	std::tm tm{};
#if defined(_WIN32)
	localtime_s(&tm, &t);
#else
	localtime_r(&t, &tm);
#endif
	char buf[16];
	std::strftime(buf, sizeof(buf), "%H:%M:%S", &tm);
	char out[24];
	std::snprintf(out, sizeof(out), "%s.%03d", buf, ms);
	return out;
}

}


int ResultsStore::onSqlTrace(unsigned type, void* self, void* stmt, void* sql)
{
	if (type != SQLITE_TRACE_STMT)
		return 0;
	auto* store = static_cast<ResultsStore*>(self);
	try {
		std::string text;
		if (char* expanded = sqlite3_expanded_sql(static_cast<sqlite3_stmt*>(stmt))) {
			text = expanded;
			sqlite3_free(expanded);
		}
		else if (sql != nullptr) {
			text = static_cast<const char*>(sql);
		}

		const char* ws = " \t\r\n";
		const size_t first = text.find_first_not_of(ws);
		text = (first == std::string::npos) ? std::string()
		     : text.substr(first, text.find_last_not_of(ws) - first + 1);

		std::string one_line;
		one_line.reserve(text.size());
		for (char c : text) {
			const bool space = (c == ' ' || c == '\t' || c == '\r' || c == '\n');
			if (!space)
				one_line += c;
			else if (one_line.empty() || one_line.back() != ' ')
				one_line += ' ';
		}

		store->m_sql_log.push_back({ localTimeWithMs(), std::move(text), std::move(one_line) });
		if (store->m_sql_log.size() > MAX_SQL_LOG_ENTRIES)
			store->m_sql_log.pop_front();
		store->m_sql_log_total++;
	}
	catch (...) {
		// Called from inside SQLite: never let an exception out.
	}
	return 0;
}


ResultsStore::ResultsStore(const std::filesystem::path& db_file)
	: m_db(db_file, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE, 1000)
{
	sqlite3_trace_v2(m_db.getHandle(), SQLITE_TRACE_STMT, &ResultsStore::onSqlTrace, this);

	sqlite3_update_hook(m_db.getHandle(), &ResultsStore::onRowChange, this);

	// Off by default in SQLite, per connection: makes REFERENCES enforced.
	m_db.exec("PRAGMA foreign_keys = ON");
	migrate();
}


ResultsStore::~ResultsStore()
{
	// The log and counters are destroyed before m_db closes: unhook first.
	sqlite3_trace_v2(m_db.getHandle(), 0, nullptr, nullptr);
	sqlite3_update_hook(m_db.getHandle(), nullptr, nullptr);
}


void ResultsStore::onRowChange(void* self, int, const char*, const char* table, long long)
{
	auto& versions = static_cast<ResultsStore*>(self)->m_table_versions;
	try {
		auto it = versions.find(std::string_view(table));
		if (it == versions.end())
			it = versions.emplace(table, 0).first;
		it->second++;
	}
	catch (...) {
		// Called from inside SQLite: never let an exception out.
	}
}


uint64_t ResultsStore::tableVersion(std::string_view table) const
{
	auto it = m_table_versions.find(table);
	return it == m_table_versions.end() ? 0 : it->second;
}


void ResultsStore::migrate()
{
	const int version = m_db.execAndGet("PRAGMA user_version").getInt();

	if (version > CURRENT_SCHEMA_VERSION) {
		// Written by a newer EarTrainer. Its changes should only add things,
		// so keep going, but don't touch the version.
		spdlog::warn("history database is schema version {}, newer than this build's {}",
		             version, CURRENT_SCHEMA_VERSION);
		return;
	}
	if (version == CURRENT_SCHEMA_VERSION)
		return;

	SQLite::Transaction tx(m_db);

	if (version < 1) {
		m_db.exec(R"sql(
			CREATE TABLE sessions (
				id                INTEGER PRIMARY KEY,
				game              TEXT    NOT NULL,
				started_at        TEXT    NOT NULL,
				ended_at          TEXT    NOT NULL,
				completed         INTEGER NOT NULL,
				questions_planned INTEGER NOT NULL
			);

			CREATE TABLE answers (
				id             INTEGER PRIMARY KEY,
				session_id     INTEGER NOT NULL REFERENCES sessions(id) ON DELETE CASCADE,
				question_num   INTEGER NOT NULL,
				correct_answer TEXT    NOT NULL,
				first_guess    TEXT    NOT NULL,
				correct        INTEGER NOT NULL,
				notes          TEXT    NOT NULL,
				response_ms    INTEGER NOT NULL
			);

			CREATE INDEX answers_session ON answers(session_id);
		)sql");
	}


	// PRAGMA can't take a bound parameter; the value is our own constant.
	m_db.exec("PRAGMA user_version = " + std::to_string(CURRENT_SCHEMA_VERSION));
	tx.commit();

	spdlog::info("history database schema upgraded from version {} to {}",
	             version, CURRENT_SCHEMA_VERSION);
}


GameStats ResultsStore::gameStats(std::string_view game)
{
	GameStats stats;
	const std::string game_id(game);

	{
		SQLite::Statement q(m_db,
			"SELECT COUNT(*) FROM sessions WHERE game = ?");
		q.bind(1, game_id);
		if (q.executeStep())
			stats.sessions = q.getColumn(0).getInt();
	}

	{
		SQLite::Statement q(m_db, R"sql(
			SELECT a.correct_answer, COUNT(*), SUM(a.correct), AVG(a.response_ms)
			FROM answers a JOIN sessions s ON s.id = a.session_id
			WHERE s.game = ?
			GROUP BY a.correct_answer
			ORDER BY CAST(SUM(a.correct) AS REAL) / COUNT(*) DESC, COUNT(*) DESC, a.correct_answer
		)sql");
		q.bind(1, game_id);
		while (q.executeStep()) {
			AnswerStats a;
			a.answer = q.getColumn(0).getString();
			a.asked = q.getColumn(1).getInt();
			a.correct = q.getColumn(2).getInt();
			a.avg_response_ms = q.getColumn(3).getDouble();
			stats.answered += a.asked;
			stats.correct += a.correct;
			stats.per_answer.push_back(std::move(a));
		}
	}

	// ORDER BY n DESC matters: the loop below keeps only the first row per answer.
	{
		SQLite::Statement q(m_db, R"sql(
			SELECT a.correct_answer, a.first_guess, COUNT(*) AS n
			FROM answers a JOIN sessions s ON s.id = a.session_id
			WHERE s.game = ? AND a.correct = 0
			GROUP BY a.correct_answer, a.first_guess
			ORDER BY a.correct_answer, n DESC, a.first_guess
		)sql");
		q.bind(1, game_id);
		while (q.executeStep()) {
			const std::string answer = q.getColumn(0).getString();
			for (AnswerStats& a : stats.per_answer) {
				if (a.answer == answer && a.most_confused_with.empty()) {
					a.most_confused_with = q.getColumn(1).getString();
					a.confused_count = q.getColumn(2).getInt();
					break;
				}
			}
		}
	}

	return stats;
}


int ResultsStore::sessionCount()
{
	try {
		return m_db.execAndGet("SELECT COUNT(*) FROM sessions").getInt();
	}
	catch (const SQLite::Exception& e) {
		spdlog::error("could not count saved games: {}", e.what());
		return -1;
	}
}


bool ResultsStore::deleteAllSavedData()
{
	// Every table holding results; children first (answers references sessions).
	static constexpr const char* RESULT_TABLES[] = { "answers", "sessions" };

	try {
		SQLite::Transaction tx(m_db);
		for (const char* table : RESULT_TABLES)
			m_db.exec(std::string("DELETE FROM ") + table);
		tx.commit();
	}
	catch (const SQLite::Exception& e) {
		spdlog::error("could not delete saved data: {}", e.what());
		return false;
	}

	// DELETE-without-WHERE can empty a table without reporting each row to
	// the update hook (SQLite's "truncate optimization"; skipped today only
	// because answers has a foreign key). Count the change here regardless, so
	// the database viewer always reloads.
	for (const char* table : RESULT_TABLES)
		m_table_versions[table]++;

	// VACUUM can't run inside a transaction.
	try {
		m_db.exec("VACUUM");
	}
	catch (const SQLite::Exception& e) {
		spdlog::warn("saved data deleted, but compacting the database failed: {}", e.what());
	}

	spdlog::info("deleted all saved game data");
	return true;
}


bool ResultsStore::saveQuizSession(const QuizSession& session)
{
	try {
		SQLite::Transaction tx(m_db);

		SQLite::Statement insert_session(m_db,
			"INSERT INTO sessions (game, started_at, ended_at, completed, questions_planned) "
			"VALUES (?, ?, ?, ?, ?)");
		insert_session.bind(1, session.game);
		insert_session.bind(2, toIsoUtc(session.started_at));
		insert_session.bind(3, toIsoUtc(session.ended_at));
		insert_session.bind(4, session.completed ? 1 : 0);
		insert_session.bind(5, session.questions_planned);
		insert_session.exec();

		const int64_t session_id = m_db.getLastInsertRowid();

		SQLite::Statement insert_answer(m_db,
			"INSERT INTO answers (session_id, question_num, correct_answer, first_guess, "
			"correct, notes, response_ms) VALUES (?, ?, ?, ?, ?, ?, ?)");
		for (const QuizAnswer& a : session.answers) {
			insert_answer.bind(1, session_id);
			insert_answer.bind(2, a.question_num);
			insert_answer.bind(3, a.correct_answer);
			insert_answer.bind(4, a.first_guess);
			insert_answer.bind(5, a.correct ? 1 : 0);
			insert_answer.bind(6, joinNotes(a.notes));
			insert_answer.bind(7, a.response_ms);
			insert_answer.exec();
			insert_answer.reset();
		}

		tx.commit();
		return true;
	}
	catch (const SQLite::Exception& e) {
		spdlog::error("could not save {} session: {}", session.game, e.what());
		return false;
	}
}

#include "db/stats/GameStatsRepository.h"
#include "db/core/SqliteStatement.h"
#include <utility>

GameStatsRepository::GameStatsRepository(std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

bool GameStatsRepository::recordScore(int64_t userId, const std::string &gameId,
                                      int64_t score, int64_t level,
                                      int64_t lines) {
  if (userId <= 0 || gameId.empty() || score < 0) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement checkStmt(handle,
                            "SELECT 1 FROM games WHERE id = ? LIMIT 1;");
  if (!checkStmt.isValid()) {
    return false;
  }
  checkStmt.bind(1, gameId);
  if (!checkStmt.step()) {
    return false;
  }
  SqliteStatement insertStmt(
      handle, "INSERT INTO game_stats (user_id, game_id, score, level, lines) "
              "VALUES (?, ?, ?, ?, ?);");
  if (!insertStmt.isValid()) {
    return false;
  }
  insertStmt.bind(1, userId);
  insertStmt.bind(2, gameId);
  insertStmt.bind(3, score);
  insertStmt.bind(4, level);
  insertStmt.bind(5, lines);
  return insertStmt.stepResult() == SQLITE_DONE;
}

nlohmann::json
GameStatsRepository::getUserGameStats(int64_t userId,
                                      const std::string &gameId) {
  nlohmann::json result = {{"game_id", gameId},
                           {"best_score", 0},
                           {"best_level", 1},
                           {"best_lines", 0},
                           {"games_played", 0}};
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return result;
  }
  SqliteStatement stmt(
      handle, "SELECT COALESCE(MAX(score), 0), COALESCE(MAX(level), 1), "
              "COALESCE(MAX(lines), 0), COUNT(*) "
              "FROM game_stats WHERE user_id = ? AND game_id = ?;");
  if (!stmt.isValid()) {
    return result;
  }
  stmt.bind(1, userId);
  stmt.bind(2, gameId);
  if (stmt.step()) {
    result["best_score"] = stmt.getInt64(0);
    result["best_level"] = stmt.getInt64(1);
    result["best_lines"] = stmt.getInt64(2);
    result["games_played"] = stmt.getInt64(3);
  }
  return result;
}

nlohmann::json GameStatsRepository::getAllUserStats(int64_t userId) {
  nlohmann::json list = nlohmann::json::array();
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return list;
  }
  SqliteStatement stmt(
      handle, "SELECT g.id, g.title, "
              "COALESCE(MAX(s.score), 0), "
              "COALESCE(MAX(s.level), 1), "
              "COALESCE(MAX(s.lines), 0), "
              "COUNT(s.id) "
              "FROM games g "
              "LEFT JOIN game_stats s ON s.game_id = g.id AND s.user_id = ? "
              "GROUP BY g.id, g.title "
              "ORDER BY g.rowid ASC;");
  if (!stmt.isValid()) {
    return list;
  }
  stmt.bind(1, userId);
  while (stmt.step()) {
    list.push_back({{"game_id", stmt.getText(0)},
                    {"title", stmt.getText(1)},
                    {"best_score", stmt.getInt64(2)},
                    {"best_level", stmt.getInt64(3)},
                    {"best_lines", stmt.getInt64(4)},
                    {"games_played", stmt.getInt64(5)}});
  }
  return list;
}

nlohmann::json GameStatsRepository::getUserHistory(int64_t userId, int limit) {
  nlohmann::json list = nlohmann::json::array();
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return list;
  }
  SqliteStatement stmt(
      handle, "SELECT s.id, s.game_id, g.title, s.score, s.level, s.lines, "
              "datetime(s.played_at, 'localtime') "
              "FROM game_stats s "
              "JOIN games g ON g.id = s.game_id "
              "WHERE s.user_id = ? "
              "ORDER BY s.id DESC "
              "LIMIT ?;");
  if (!stmt.isValid()) {
    return list;
  }
  stmt.bind(1, userId);
  stmt.bind(2, static_cast<int64_t>(limit));
  while (stmt.step()) {
    list.push_back({{"id", stmt.getInt64(0)},
                    {"game_id", stmt.getText(1)},
                    {"title", stmt.getText(2)},
                    {"score", stmt.getInt64(3)},
                    {"level", stmt.getInt64(4)},
                    {"lines", stmt.getInt64(5)},
                    {"played_at", stmt.getText(6)}});
  }
  return list;
}

nlohmann::json GameStatsRepository::getLeaderboard(const std::string &gameId,
                                                   int limit) {
  nlohmann::json list = nlohmann::json::array();
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return list;
  }
  SqliteStatement stmt(
      handle, "SELECT u.username, MAX(s.score) AS top_score, MAX(s.level) AS "
              "top_level, MAX(s.lines) AS top_lines "
              "FROM game_stats s "
              "JOIN users u ON u.id = s.user_id "
              "WHERE s.game_id = ? "
              "GROUP BY s.user_id "
              "ORDER BY top_score DESC "
              "LIMIT ?;");
  if (!stmt.isValid()) {
    return list;
  }
  stmt.bind(1, gameId);
  stmt.bind(2, static_cast<int64_t>(limit));
  while (stmt.step()) {
    list.push_back({{"username", stmt.getText(0)},
                    {"score", stmt.getInt64(1)},
                    {"level", stmt.getInt64(2)},
                    {"lines", stmt.getInt64(3)}});
  }
  return list;
}

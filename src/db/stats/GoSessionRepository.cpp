#include "db/stats/GoSessionRepository.h"
#include "db/core/SqliteStatement.h"
#include <utility>

GoSessionRepository::GoSessionRepository(std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

int64_t GoSessionRepository::createSession(int64_t userId, int boardSize,
                                           int level, double komi,
                                           const std::string &playerColor,
                                           bool twoPlayers) {
  if (userId <= 0) {
    return -1;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return -1;
  }
  SqliteStatement stmt(handle,
                       "INSERT INTO go_sessions (user_id, board_size, level, "
                       "komi, player_color, two_players) "
                       "VALUES (?, ?, ?, ?, ?, ?);");
  if (!stmt.isValid()) {
    return -1;
  }
  stmt.bind(1, userId);
  stmt.bind(2, static_cast<int64_t>(boardSize));
  stmt.bind(3, static_cast<int64_t>(level));
  stmt.bind(4, komi);
  stmt.bind(5, playerColor);
  stmt.bind(6, static_cast<int64_t>(twoPlayers ? 1 : 0));
  if (stmt.stepResult() != SQLITE_DONE) {
    return -1;
  }
  return db->lastInsertRowId();
}

bool GoSessionRepository::appendMove(int64_t sessionId, int64_t userId,
                                     int moveNumber, const std::string &color,
                                     const std::string &vertex,
                                     int capturedCount, int thinkMs,
                                     int blackCaptures, int whiteCaptures) {
  if (userId <= 0 || sessionId <= 0) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement checkStmt(
      handle, "SELECT id FROM go_sessions WHERE id = ? AND user_id = ?;");
  if (!checkStmt.isValid()) {
    return false;
  }
  checkStmt.bind(1, sessionId);
  checkStmt.bind(2, userId);
  if (!checkStmt.step()) {
    return false;
  }
  SqliteStatement insStmt(handle,
                          "INSERT INTO go_move_logs (session_id, move_number, "
                          "color, vertex, captured_count, think_ms) "
                          "VALUES (?, ?, ?, ?, ?, ?);");
  if (!insStmt.isValid()) {
    return false;
  }
  insStmt.bind(1, sessionId);
  insStmt.bind(2, static_cast<int64_t>(moveNumber));
  insStmt.bind(3, color);
  insStmt.bind(4, vertex);
  insStmt.bind(5, static_cast<int64_t>(capturedCount));
  insStmt.bind(6, static_cast<int64_t>(thinkMs));
  if (insStmt.stepResult() != SQLITE_DONE) {
    return false;
  }
  SqliteStatement updStmt(
      handle, "UPDATE go_sessions SET moves_count = ?, black_captures = ?, "
              "white_captures = ?, "
              "updated_at = datetime('now') WHERE id = ? AND user_id = ?;");
  if (!updStmt.isValid()) {
    return false;
  }
  updStmt.bind(1, static_cast<int64_t>(moveNumber));
  updStmt.bind(2, static_cast<int64_t>(blackCaptures));
  updStmt.bind(3, static_cast<int64_t>(whiteCaptures));
  updStmt.bind(4, sessionId);
  updStmt.bind(5, userId);
  return updStmt.stepResult() == SQLITE_DONE;
}

bool GoSessionRepository::finishSession(int64_t sessionId, int64_t userId,
                                        const std::string &status,
                                        const std::string &winner,
                                        const std::string &scoreText,
                                        int blackCaptures, int whiteCaptures) {
  if (userId <= 0 || sessionId <= 0) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement stmt(
      handle,
      "UPDATE go_sessions SET status = ?, winner = ?, score_text = ?, "
      "black_captures = ?, white_captures = ?, updated_at = datetime('now') "
      "WHERE id = ? AND user_id = ?;");
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, status);
  stmt.bind(2, winner);
  stmt.bind(3, scoreText);
  stmt.bind(4, static_cast<int64_t>(blackCaptures));
  stmt.bind(5, static_cast<int64_t>(whiteCaptures));
  stmt.bind(6, sessionId);
  stmt.bind(7, userId);
  return stmt.stepResult() == SQLITE_DONE;
}

nlohmann::json GoSessionRepository::getActiveSession(int64_t userId) {
  if (userId <= 0) {
    return nullptr;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return nullptr;
  }
  SqliteStatement stmt(handle,
                       "SELECT id FROM go_sessions WHERE user_id = ? AND "
                       "status = 'active' AND moves_count > 0 "
                       "ORDER BY updated_at DESC LIMIT 1;");
  if (!stmt.isValid()) {
    return nullptr;
  }
  stmt.bind(1, userId);
  if (!stmt.step()) {
    return nullptr;
  }
  int64_t sessionId = stmt.getInt64(0);
  if (sessionId <= 0) {
    return nullptr;
  }
  return fetchSessionDetailsLocked(handle, sessionId, userId);
}

nlohmann::json GoSessionRepository::getHistoryList(int64_t userId, int limit) {
  nlohmann::json list = nlohmann::json::array();
  if (userId <= 0) {
    return list;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return list;
  }
  SqliteStatement stmt(
      handle,
      "SELECT id, board_size, level, komi, player_color, two_players, status, "
      "winner, score_text, black_captures, white_captures, moves_count, "
      "created_at "
      "FROM go_sessions WHERE user_id = ? AND moves_count > 0 "
      "ORDER BY updated_at DESC LIMIT ?;");
  if (!stmt.isValid()) {
    return list;
  }
  stmt.bind(1, userId);
  stmt.bind(2, static_cast<int64_t>(limit));
  while (stmt.step()) {
    list.push_back({{"id", stmt.getInt64(0)},
                    {"board_size", stmt.getInt64(1)},
                    {"level", stmt.getInt64(2)},
                    {"komi", stmt.getDouble(3)},
                    {"player_color", stmt.getText(4)},
                    {"two_players", stmt.getInt64(5) != 0},
                    {"status", stmt.getText(6)},
                    {"winner", stmt.getText(7)},
                    {"score_text", stmt.getText(8)},
                    {"black_captures", stmt.getInt64(9)},
                    {"white_captures", stmt.getInt64(10)},
                    {"moves_count", stmt.getInt64(11)},
                    {"created_at", stmt.getText(12)}});
  }
  return list;
}

nlohmann::json GoSessionRepository::getSessionDetails(int64_t sessionId,
                                                      int64_t userId) {
  if (userId <= 0 || sessionId <= 0) {
    return nullptr;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return nullptr;
  }
  return fetchSessionDetailsLocked(handle, sessionId, userId);
}

nlohmann::json GoSessionRepository::fetchSessionDetailsLocked(sqlite3 *handle,
                                                              int64_t sessionId,
                                                              int64_t userId) {
  SqliteStatement stmt(
      handle,
      "SELECT id, board_size, level, komi, player_color, two_players, status, "
      "winner, score_text, black_captures, white_captures, moves_count, "
      "created_at "
      "FROM go_sessions WHERE id = ? AND user_id = ?;");
  if (!stmt.isValid()) {
    return nullptr;
  }
  stmt.bind(1, sessionId);
  stmt.bind(2, userId);
  if (!stmt.step()) {
    return nullptr;
  }
  nlohmann::json session = {{"id", stmt.getInt64(0)},
                            {"board_size", stmt.getInt64(1)},
                            {"level", stmt.getInt64(2)},
                            {"komi", stmt.getDouble(3)},
                            {"player_color", stmt.getText(4)},
                            {"two_players", stmt.getInt64(5) != 0},
                            {"status", stmt.getText(6)},
                            {"winner", stmt.getText(7)},
                            {"score_text", stmt.getText(8)},
                            {"black_captures", stmt.getInt64(9)},
                            {"white_captures", stmt.getInt64(10)},
                            {"moves_count", stmt.getInt64(11)},
                            {"created_at", stmt.getText(12)}};
  nlohmann::json moves = nlohmann::json::array();
  SqliteStatement mStmt(
      handle,
      "SELECT move_number, color, vertex, captured_count, think_ms "
      "FROM go_move_logs WHERE session_id = ? ORDER BY move_number ASC;");
  if (mStmt.isValid()) {
    mStmt.bind(1, sessionId);
    while (mStmt.step()) {
      moves.push_back({{"move_number", mStmt.getInt64(0)},
                       {"color", mStmt.getText(1)},
                       {"vertex", mStmt.getText(2)},
                       {"captured_count", mStmt.getInt64(3)},
                       {"think_ms", mStmt.getInt64(4)}});
    }
  }
  session["moves"] = std::move(moves);
  return session;
}

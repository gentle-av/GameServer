#include "db/stats/ChessSessionRepository.h"
#include "db/core/SqliteStatement.h"
#include <algorithm>
#include <utility>

ChessSessionRepository::ChessSessionRepository(
    std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

int64_t ChessSessionRepository::startSession(int64_t userId, int level,
                                             const std::string &playerColor) {
  if (userId <= 0) {
    return 0;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return 0;
  }
  SqliteStatement closeOld(handle,
                           "UPDATE chess_sessions SET status = 'ABANDONED', "
                           "updated_at = CURRENT_TIMESTAMP "
                           "WHERE user_id = ? AND status = 'ACTIVE';");
  if (closeOld.isValid()) {
    closeOld.bind(1, userId);
    closeOld.stepResult();
  }
  SqliteStatement stmt(
      handle,
      "INSERT INTO chess_sessions (user_id, level, player_color, status) "
      "VALUES (?, ?, ?, 'ACTIVE');");
  if (!stmt.isValid()) {
    return 0;
  }
  stmt.bind(1, userId);
  stmt.bind(2, static_cast<int64_t>(level));
  stmt.bind(3, playerColor == "b" ? "b" : "w");
  if (stmt.stepResult() != SQLITE_DONE) {
    return 0;
  }
  return db->lastInsertRowId();
}

bool ChessSessionRepository::appendMove(int64_t userId,
                                        const ChessMoveLogInput &input) {
  if (userId <= 0 || input.sessionId <= 0 || input.uci.empty()) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement logStmt(
      handle, "INSERT INTO chess_move_logs "
              "(session_id, user_id, ply, side, uci, san, think_time_ms, "
              "is_analysis, hint_used, eval_cp, cp_loss, move_points, quality) "
              "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
  if (!logStmt.isValid()) {
    return false;
  }
  logStmt.bind(1, input.sessionId);
  logStmt.bind(2, userId);
  logStmt.bind(3, static_cast<int64_t>(input.ply));
  logStmt.bind(4, input.side == "b" ? "b" : "w");
  logStmt.bind(5, input.uci);
  logStmt.bind(6, input.san);
  logStmt.bind(7, input.thinkTimeMs > 0 ? input.thinkTimeMs : 0);
  logStmt.bind(8, static_cast<int64_t>(input.isAnalysis ? 1 : 0));
  logStmt.bind(9, static_cast<int64_t>(input.hintUsed ? 1 : 0));
  logStmt.bind(10, static_cast<int64_t>(input.evalCp));
  logStmt.bind(11, static_cast<int64_t>(input.cpLoss));
  logStmt.bind(12, static_cast<int64_t>(input.movePoints));
  logStmt.bind(13, input.quality);
  if (logStmt.stepResult() != SQLITE_DONE) {
    return false;
  }
  if (input.isAnalysis) {
    SqliteStatement updAnalysis(handle, "UPDATE chess_sessions SET "
                                        "analysis_moves = analysis_moves + 1, "
                                        "total_think_ms = total_think_ms + ?, "
                                        "updated_at = CURRENT_TIMESTAMP "
                                        "WHERE id = ? AND user_id = ?;");
    if (updAnalysis.isValid()) {
      updAnalysis.bind(1, input.thinkTimeMs > 0 ? input.thinkTimeMs : 0);
      updAnalysis.bind(2, input.sessionId);
      updAnalysis.bind(3, userId);
      updAnalysis.stepResult();
    }
    return true;
  }
  SqliteStatement updSession(handle, "UPDATE chess_sessions SET "
                                     "uci_moves = ?, "
                                     "san_moves = ?, "
                                     "moves_count = ?, "
                                     "move_score = MAX(0, move_score + ?), "
                                     "total_think_ms = total_think_ms + ?, "
                                     "updated_at = CURRENT_TIMESTAMP "
                                     "WHERE id = ? AND user_id = ?;");
  if (!updSession.isValid()) {
    return false;
  }
  updSession.bind(1, input.uciMoves);
  updSession.bind(2, input.sanMoves);
  updSession.bind(3, static_cast<int64_t>(input.movesCount));
  updSession.bind(4, static_cast<int64_t>(input.movePoints));
  updSession.bind(5, input.thinkTimeMs > 0 ? input.thinkTimeMs : 0);
  updSession.bind(6, input.sessionId);
  updSession.bind(7, userId);
  return updSession.stepResult() == SQLITE_DONE;
}

ChessHintLogResult
ChessSessionRepository::logHintRequest(int64_t userId,
                                       const ChessHintLogInput &input) {
  ChessHintLogResult res;
  int limit = input.maxHints > 0 ? input.maxHints : 3;
  if (userId <= 0 || input.sessionId <= 0) {
    res.allowed = true;
    res.hintsUsed = 0;
    res.hintsRemaining = limit;
    return res;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return res;
  }
  SqliteStatement readStmt(
      handle,
      "SELECT hints_used FROM chess_sessions WHERE id = ? AND user_id = ?;");
  if (!readStmt.isValid()) {
    return res;
  }
  readStmt.bind(1, input.sessionId);
  readStmt.bind(2, userId);
  int used = 0;
  if (readStmt.step()) {
    used = static_cast<int>(readStmt.getInt64(0));
  }
  if (used >= limit) {
    res.allowed = false;
    res.hintsUsed = used;
    res.hintsRemaining = 0;
    return res;
  }
  SqliteStatement insStmt(
      handle,
      "INSERT INTO chess_hint_logs (session_id, user_id, ply, side, advice) "
      "VALUES (?, ?, ?, ?, ?);");
  if (insStmt.isValid()) {
    insStmt.bind(1, input.sessionId);
    insStmt.bind(2, userId);
    insStmt.bind(3, static_cast<int64_t>(input.ply));
    insStmt.bind(4, input.side == "b" ? "b" : "w");
    insStmt.bind(5, input.advice);
    insStmt.stepResult();
  }
  int nextUsed = used + 1;
  SqliteStatement updStmt(handle, "UPDATE chess_sessions SET "
                                  "hints_used = ?, "
                                  "updated_at = CURRENT_TIMESTAMP "
                                  "WHERE id = ? AND user_id = ?;");
  if (updStmt.isValid()) {
    updStmt.bind(1, static_cast<int64_t>(nextUsed));
    updStmt.bind(2, input.sessionId);
    updStmt.bind(3, userId);
    updStmt.stepResult();
  }
  res.allowed = true;
  res.hintsUsed = nextUsed;
  res.hintsRemaining = std::max(0, limit - nextUsed);
  return res;
}

bool ChessSessionRepository::updateMoveEval(int64_t userId, int64_t sessionId,
                                            int ply, int evalCp, int cpLoss,
                                            int movePoints,
                                            const std::string &quality) {
  if (userId <= 0 || sessionId <= 0 || ply <= 0) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement updLog(
      handle,
      "UPDATE chess_move_logs SET "
      "eval_cp = ?, cp_loss = ?, move_points = ?, quality = ? "
      "WHERE id = ("
      "  SELECT id FROM chess_move_logs "
      "  WHERE user_id = ? AND session_id = ? AND ply = ? AND is_analysis = 0 "
      "  ORDER BY id DESC LIMIT 1"
      ");");
  if (!updLog.isValid()) {
    return false;
  }
  updLog.bind(1, static_cast<int64_t>(evalCp));
  updLog.bind(2, static_cast<int64_t>(cpLoss));
  updLog.bind(3, static_cast<int64_t>(movePoints));
  updLog.bind(4, quality);
  updLog.bind(5, userId);
  updLog.bind(6, sessionId);
  updLog.bind(7, static_cast<int64_t>(ply));
  if (updLog.stepResult() != SQLITE_DONE) {
    return false;
  }
  SqliteStatement updSess(
      handle, "UPDATE chess_sessions SET "
              "move_score = MAX(0, ("
              "  SELECT COALESCE(SUM(move_points), 0) FROM chess_move_logs "
              "  WHERE session_id = ? AND user_id = ? AND is_analysis = 0"
              ")), "
              "updated_at = CURRENT_TIMESTAMP "
              "WHERE id = ? AND user_id = ?;");
  if (updSess.isValid()) {
    updSess.bind(1, sessionId);
    updSess.bind(2, userId);
    updSess.bind(3, sessionId);
    updSess.bind(4, userId);
    updSess.stepResult();
  }
  return true;
}

bool ChessSessionRepository::finishSession(int64_t userId, int64_t sessionId,
                                           const std::string &result,
                                           int64_t score, int movesCount,
                                           const std::string &uciMoves,
                                           const std::string &sanMoves) {
  if (userId <= 0 || result.empty()) {
    return false;
  }
  std::string normalizedResult = result == "RESIGN" ? "LOSS" : result;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  std::string playerColor = "w";
  int level = 1;
  if (sessionId > 0) {
    SqliteStatement readSess(handle,
                             "SELECT level, player_color FROM chess_sessions "
                             "WHERE id = ? AND user_id = ? LIMIT 1;");
    if (readSess.isValid()) {
      readSess.bind(1, sessionId);
      readSess.bind(2, userId);
      if (readSess.step()) {
        level = static_cast<int>(readSess.getInt64(0));
        playerColor = readSess.getText(1);
      }
    }
    SqliteStatement finishStmt(handle, "UPDATE chess_sessions SET "
                                       "status = 'COMPLETED', "
                                       "uci_moves = ?, "
                                       "san_moves = ?, "
                                       "moves_count = ?, "
                                       "updated_at = CURRENT_TIMESTAMP "
                                       "WHERE id = ? AND user_id = ?;");
    if (finishStmt.isValid()) {
      finishStmt.bind(1, uciMoves);
      finishStmt.bind(2, sanMoves);
      finishStmt.bind(3, static_cast<int64_t>(movesCount));
      finishStmt.bind(4, sessionId);
      finishStmt.bind(5, userId);
      finishStmt.stepResult();
    }
  }
  SqliteStatement stmt(
      handle, "INSERT INTO chess_games (user_id, level, player_color, result, "
              "score, moves_count, uci_moves, san_moves) "
              "VALUES (?, ?, ?, ?, ?, ?, ?, ?);");
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, userId);
  stmt.bind(2, static_cast<int64_t>(level));
  stmt.bind(3, playerColor == "b" ? "b" : "w");
  stmt.bind(4, normalizedResult);
  stmt.bind(5, score);
  stmt.bind(6, static_cast<int64_t>(movesCount));
  stmt.bind(7, uciMoves);
  stmt.bind(8, sanMoves);
  return stmt.stepResult() == SQLITE_DONE;
}

bool ChessSessionRepository::abandonSession(int64_t userId, int64_t sessionId) {
  if (userId <= 0) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  if (sessionId > 0) {
    SqliteStatement stmt(handle,
                         "UPDATE chess_sessions SET status = 'ABANDONED', "
                         "updated_at = CURRENT_TIMESTAMP "
                         "WHERE id = ? AND user_id = ? AND status = 'ACTIVE';");
    if (!stmt.isValid()) {
      return false;
    }
    stmt.bind(1, sessionId);
    stmt.bind(2, userId);
    return stmt.stepResult() == SQLITE_DONE;
  }
  SqliteStatement stmt(handle,
                       "UPDATE chess_sessions SET status = 'ABANDONED', "
                       "updated_at = CURRENT_TIMESTAMP "
                       "WHERE user_id = ? AND status = 'ACTIVE';");
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, userId);
  return stmt.stepResult() == SQLITE_DONE;
}

nlohmann::json ChessSessionRepository::getActiveSession(int64_t userId) {
  nlohmann::json out = nullptr;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return out;
  }
  SqliteStatement stmt(
      handle,
      "SELECT id, level, player_color, moves_count, uci_moves, san_moves, "
      "move_score, total_think_ms, analysis_moves, hints_used, "
      "datetime(updated_at, 'localtime') "
      "FROM chess_sessions "
      "WHERE user_id = ? AND status = 'ACTIVE' AND uci_moves != '' "
      "ORDER BY id DESC LIMIT 1;");
  if (!stmt.isValid()) {
    return out;
  }
  stmt.bind(1, userId);
  if (stmt.step()) {
    int64_t sessionId = stmt.getInt64(0);
    nlohmann::json moveEvals = nlohmann::json::array();
    SqliteStatement evalStmt(handle,
                             "SELECT ply, quality, move_points, cp_loss "
                             "FROM chess_move_logs "
                             "WHERE session_id = ? AND user_id = ? AND "
                             "is_analysis = 0 AND quality != '' "
                             "ORDER BY ply ASC;");
    if (evalStmt.isValid()) {
      evalStmt.bind(1, sessionId);
      evalStmt.bind(2, userId);
      while (evalStmt.step()) {
        moveEvals.push_back({{"ply", evalStmt.getInt64(0)},
                             {"quality", evalStmt.getText(1)},
                             {"points", evalStmt.getInt64(2)},
                             {"cp_loss", evalStmt.getInt64(3)}});
      }
    }
    out = {{"id", sessionId},
           {"level", stmt.getInt64(1)},
           {"player_color", stmt.getText(2)},
           {"moves_count", stmt.getInt64(3)},
           {"uci_moves", stmt.getText(4)},
           {"san_moves", stmt.getText(5)},
           {"move_score", stmt.getInt64(6)},
           {"total_think_ms", stmt.getInt64(7)},
           {"analysis_moves", stmt.getInt64(8)},
           {"hints_used", stmt.getInt64(9)},
           {"updated_at", stmt.getText(10)},
           {"move_evals", moveEvals}};
  }
  return out;
}

nlohmann::json ChessSessionRepository::getUserChessStats(int64_t userId) {
  nlohmann::json stats = {{"total_games", 0},
                          {"wins", 0},
                          {"losses", 0},
                          {"draws", 0},
                          {"white_wins", 0},
                          {"black_wins", 0},
                          {"total_player_moves", 0},
                          {"total_bot_moves", 0},
                          {"analysis_moves", 0},
                          {"hints_used", 0},
                          {"avg_player_think_ms", 0},
                          {"total_player_think_ms", 0},
                          {"max_player_think_ms", 0},
                          {"best_moves", 0},
                          {"good_moves", 0},
                          {"inaccuracies", 0},
                          {"mistakes", 0},
                          {"blunders", 0},
                          {"avg_cp_loss", 0},
                          {"total_move_points", 0}};
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return stats;
  }
  SqliteStatement gameStmt(
      handle,
      "SELECT COUNT(*), "
      "COALESCE(SUM(CASE WHEN result = 'WIN' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN result = 'LOSS' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN result = 'DRAW' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN result = 'WIN' AND player_color = 'w' THEN "
      "1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN result = 'WIN' AND player_color = 'b' THEN "
      "1 ELSE 0 END), 0) "
      "FROM chess_games WHERE user_id = ?;");
  if (gameStmt.isValid()) {
    gameStmt.bind(1, userId);
    if (gameStmt.step()) {
      stats["total_games"] = gameStmt.getInt64(0);
      stats["wins"] = gameStmt.getInt64(1);
      stats["losses"] = gameStmt.getInt64(2);
      stats["draws"] = gameStmt.getInt64(3);
      stats["white_wins"] = gameStmt.getInt64(4);
      stats["black_wins"] = gameStmt.getInt64(5);
    }
  }
  SqliteStatement moveStmt(
      handle,
      "SELECT "
      "COALESCE(SUM(CASE WHEN l.is_analysis = 0 AND l.side = s.player_color "
      "THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.is_analysis = 0 AND l.side != s.player_color "
      "THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.is_analysis = 1 THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(l.hint_used), 0), "
      "COALESCE(AVG(CASE WHEN l.is_analysis = 0 AND l.side = s.player_color "
      "AND l.think_time_ms > 0 THEN l.think_time_ms END), 0), "
      "COALESCE(SUM(CASE WHEN l.is_analysis = 0 AND l.side = s.player_color "
      "THEN l.think_time_ms ELSE 0 END), 0), "
      "COALESCE(MAX(CASE WHEN l.is_analysis = 0 AND l.side = s.player_color "
      "THEN l.think_time_ms ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.quality = 'BEST' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.quality = 'GOOD' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.quality = 'INACCURACY' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.quality = 'MISTAKE' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN l.quality = 'BLUNDER' THEN 1 ELSE 0 END), 0), "
      "COALESCE(AVG(CASE WHEN l.quality != '' THEN l.cp_loss END), 0), "
      "COALESCE(SUM(CASE WHEN l.is_analysis = 0 THEN l.move_points ELSE 0 "
      "END), 0) "
      "FROM chess_move_logs l "
      "JOIN chess_sessions s ON s.id = l.session_id "
      "WHERE l.user_id = ?;");
  if (moveStmt.isValid()) {
    moveStmt.bind(1, userId);
    if (moveStmt.step()) {
      stats["total_player_moves"] = moveStmt.getInt64(0);
      stats["total_bot_moves"] = moveStmt.getInt64(1);
      stats["analysis_moves"] = moveStmt.getInt64(2);
      stats["hints_used"] = moveStmt.getInt64(3);
      stats["avg_player_think_ms"] = moveStmt.getInt64(4);
      stats["total_player_think_ms"] = moveStmt.getInt64(5);
      stats["max_player_think_ms"] = moveStmt.getInt64(6);
      stats["best_moves"] = moveStmt.getInt64(7);
      stats["good_moves"] = moveStmt.getInt64(8);
      stats["inaccuracies"] = moveStmt.getInt64(9);
      stats["mistakes"] = moveStmt.getInt64(10);
      stats["blunders"] = moveStmt.getInt64(11);
      stats["avg_cp_loss"] = moveStmt.getInt64(12);
      stats["total_move_points"] = std::max<int64_t>(0, moveStmt.getInt64(13));
    }
  }
  return stats;
}

nlohmann::json ChessSessionRepository::getUserChessGames(int64_t userId,
                                                         int limit) {
  nlohmann::json list = nlohmann::json::array();
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return list;
  }
  SqliteStatement stmt(
      handle, "SELECT id, level, player_color, result, score, moves_count, "
              "uci_moves, san_moves, datetime(played_at, 'localtime') "
              "FROM chess_games "
              "WHERE user_id = ? "
              "ORDER BY id DESC "
              "LIMIT ?;");
  if (!stmt.isValid()) {
    return list;
  }
  stmt.bind(1, userId);
  stmt.bind(2, static_cast<int64_t>(limit));
  while (stmt.step()) {
    list.push_back({{"id", stmt.getInt64(0)},
                    {"level", stmt.getInt64(1)},
                    {"player_color", stmt.getText(2)},
                    {"result", stmt.getText(3)},
                    {"score", stmt.getInt64(4)},
                    {"moves_count", stmt.getInt64(5)},
                    {"uci_moves", stmt.getText(6)},
                    {"san_moves", stmt.getText(7)},
                    {"played_at", stmt.getText(8)}});
  }
  return list;
}

bool ChessSessionRepository::undoMoves(int64_t userId, int64_t sessionId,
                                       int targetPly,
                                       const std::string &uciMoves,
                                       const std::string &sanMoves,
                                       int movesCount) {
  if (userId <= 0 || sessionId <= 0 || targetPly < 0) {
    return false;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement delLogs(handle,
                          "DELETE FROM chess_move_logs "
                          "WHERE user_id = ? AND session_id = ? AND ply > ?;");
  if (delLogs.isValid()) {
    delLogs.bind(1, userId);
    delLogs.bind(2, sessionId);
    delLogs.bind(3, static_cast<int64_t>(targetPly));
    delLogs.stepResult();
  }
  SqliteStatement updSess(
      handle, "UPDATE chess_sessions SET "
              "uci_moves = ?, "
              "san_moves = ?, "
              "moves_count = ?, "
              "move_score = MAX(0, ("
              "  SELECT COALESCE(SUM(move_points), 0) FROM chess_move_logs "
              "  WHERE session_id = ? AND user_id = ? AND is_analysis = 0"
              ")), "
              "updated_at = CURRENT_TIMESTAMP "
              "WHERE id = ? AND user_id = ? AND status = 'ACTIVE';");
  if (!updSess.isValid()) {
    return false;
  }
  updSess.bind(1, uciMoves);
  updSess.bind(2, sanMoves);
  updSess.bind(3, static_cast<int64_t>(movesCount));
  updSess.bind(4, sessionId);
  updSess.bind(5, userId);
  updSess.bind(6, sessionId);
  updSess.bind(7, userId);
  return updSess.stepResult() == SQLITE_DONE;
}

#include "db/StatsDatabase.h"
#include "db/SqliteStatement.h"
#include <algorithm>
#include <filesystem>
#include <sstream>
#include <vector>

StatsDatabase::StatsDatabase(const std::string &dbPath) {
  std::filesystem::path path(dbPath);
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path());
  }
  if (sqlite3_open(dbPath.c_str(), &db_) == SQLITE_OK) {
    if (initSchema()) {
      migrateSchema();
      seedGames();
    }
  } else if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

StatsDatabase::~StatsDatabase() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

bool StatsDatabase::isOpen() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return db_ != nullptr;
}

bool StatsDatabase::initSchema() {
  const char *sql =
      "CREATE TABLE IF NOT EXISTS games ("
      "id TEXT PRIMARY KEY, "
      "title TEXT NOT NULL"
      ");"
      "CREATE TABLE IF NOT EXISTS game_stats ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "user_id INTEGER NOT NULL, "
      "game_id TEXT NOT NULL, "
      "score INTEGER NOT NULL DEFAULT 0, "
      "level INTEGER NOT NULL DEFAULT 1, "
      "lines INTEGER NOT NULL DEFAULT 0, "
      "played_at DATETIME DEFAULT CURRENT_TIMESTAMP, "
      "FOREIGN KEY(game_id) REFERENCES games(id)"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_game_stats_user_game ON "
      "game_stats(user_id, game_id);"
      "CREATE INDEX IF NOT EXISTS idx_game_stats_game_score ON "
      "game_stats(game_id, score DESC);"
      "CREATE TABLE IF NOT EXISTS chess_games ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "user_id INTEGER NOT NULL, "
      "level INTEGER NOT NULL DEFAULT 1, "
      "player_color TEXT NOT NULL DEFAULT 'w', "
      "result TEXT NOT NULL, "
      "score INTEGER NOT NULL DEFAULT 0, "
      "moves_count INTEGER NOT NULL DEFAULT 0, "
      "uci_moves TEXT NOT NULL, "
      "san_moves TEXT NOT NULL, "
      "played_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_games_user ON "
      "chess_games(user_id, id DESC);"
      "CREATE TABLE IF NOT EXISTS chess_sessions ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "user_id INTEGER NOT NULL, "
      "level INTEGER NOT NULL DEFAULT 1, "
      "player_color TEXT NOT NULL DEFAULT 'w', "
      "status TEXT NOT NULL DEFAULT 'ACTIVE', "
      "moves_count INTEGER NOT NULL DEFAULT 0, "
      "uci_moves TEXT NOT NULL DEFAULT '', "
      "san_moves TEXT NOT NULL DEFAULT '', "
      "move_score INTEGER NOT NULL DEFAULT 0, "
      "total_think_ms INTEGER NOT NULL DEFAULT 0, "
      "analysis_moves INTEGER NOT NULL DEFAULT 0, "
      "hints_used INTEGER NOT NULL DEFAULT 0, "
      "started_at DATETIME DEFAULT CURRENT_TIMESTAMP, "
      "updated_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_sessions_user_status ON "
      "chess_sessions(user_id, status, id DESC);"
      "CREATE TABLE IF NOT EXISTS chess_move_logs ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "session_id INTEGER NOT NULL, "
      "user_id INTEGER NOT NULL, "
      "ply INTEGER NOT NULL DEFAULT 0, "
      "side TEXT NOT NULL DEFAULT 'w', "
      "uci TEXT NOT NULL, "
      "san TEXT NOT NULL, "
      "think_time_ms INTEGER NOT NULL DEFAULT 0, "
      "is_analysis INTEGER NOT NULL DEFAULT 0, "
      "hint_used INTEGER NOT NULL DEFAULT 0, "
      "eval_cp INTEGER NOT NULL DEFAULT 0, "
      "cp_loss INTEGER NOT NULL DEFAULT 0, "
      "move_points INTEGER NOT NULL DEFAULT 0, "
      "quality TEXT NOT NULL DEFAULT '', "
      "created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_move_logs_user ON "
      "chess_move_logs(user_id, session_id);"
      "CREATE TABLE IF NOT EXISTS chess_pvp_challenges ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "from_user_id INTEGER NOT NULL, "
      "to_user_id INTEGER NOT NULL, "
      "challenger_color TEXT NOT NULL DEFAULT 'w', "
      "status TEXT NOT NULL DEFAULT 'PENDING', "
      "created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_pvp_challenges_to ON "
      "chess_pvp_challenges(to_user_id, status, id DESC);"
      "CREATE TABLE IF NOT EXISTS chess_pvp_matches ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "white_user_id INTEGER NOT NULL, "
      "black_user_id INTEGER NOT NULL, "
      "uci_moves TEXT NOT NULL DEFAULT '', "
      "san_moves TEXT NOT NULL DEFAULT '', "
      "turn TEXT NOT NULL DEFAULT 'w', "
      "status TEXT NOT NULL DEFAULT 'ACTIVE', "
      "winner_color TEXT NOT NULL DEFAULT '', "
      "created_at DATETIME DEFAULT CURRENT_TIMESTAMP, "
      "updated_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_pvp_matches_users ON "
      "chess_pvp_matches(status, white_user_id, black_user_id, id DESC);";
  char *errMsg = nullptr;
  int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errMsg);
  if (errMsg) {
    sqlite3_free(errMsg);
  }
  return rc == SQLITE_OK;
}

void StatsDatabase::migrateSchema() {
  const std::vector<std::string> alters = {
      "ALTER TABLE chess_sessions ADD COLUMN move_score INTEGER NOT NULL "
      "DEFAULT 0;",
      "ALTER TABLE chess_move_logs ADD COLUMN eval_cp INTEGER NOT NULL DEFAULT "
      "0;",
      "ALTER TABLE chess_move_logs ADD COLUMN cp_loss INTEGER NOT NULL DEFAULT "
      "0;",
      "ALTER TABLE chess_move_logs ADD COLUMN move_points INTEGER NOT NULL "
      "DEFAULT 0;",
      "ALTER TABLE chess_move_logs ADD COLUMN quality TEXT NOT NULL DEFAULT "
      "'';"};
  for (const auto &sql : alters) {
    char *errMsg = nullptr;
    sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    if (errMsg) {
      sqlite3_free(errMsg);
    }
  }
}

void StatsDatabase::seedGames() {
  const std::vector<std::pair<std::string, std::string>> games = {
      {"snake", "Змейка"},
      {"tetris", "Тетрис"},
      {"dungeon", "Подземелье"},
      {"arrows", "Стрелки"},
      {"chess", "Шахматы"}};
  for (const auto &[id, title] : games) {
    SqliteStatement stmt(
        db_, "INSERT OR IGNORE INTO games (id, title) VALUES (?, ?);");
    if (stmt.isValid()) {
      stmt.bind(1, id);
      stmt.bind(2, title);
      stmt.stepResult();
    }
  }
}

bool StatsDatabase::recordScore(int64_t userId, const std::string &gameId,
                                int64_t score, int64_t level, int64_t lines) {
  if (userId <= 0 || gameId.empty() || score < 0) {
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return false;
  }
  SqliteStatement checkStmt(db_, "SELECT 1 FROM games WHERE id = ? LIMIT 1;");
  if (!checkStmt.isValid()) {
    return false;
  }
  checkStmt.bind(1, gameId);
  if (!checkStmt.step()) {
    return false;
  }
  SqliteStatement insertStmt(
      db_, "INSERT INTO game_stats (user_id, game_id, score, level, lines) "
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

int64_t StatsDatabase::startChessSession(int64_t userId, int level,
                                         const std::string &playerColor) {
  if (userId <= 0) {
    return 0;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return 0;
  }
  SqliteStatement closeOld(db_,
                           "UPDATE chess_sessions SET status = 'ABANDONED', "
                           "updated_at = CURRENT_TIMESTAMP "
                           "WHERE user_id = ? AND status = 'ACTIVE';");
  if (closeOld.isValid()) {
    closeOld.bind(1, userId);
    closeOld.stepResult();
  }
  SqliteStatement stmt(
      db_, "INSERT INTO chess_sessions (user_id, level, player_color, status) "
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
  return sqlite3_last_insert_rowid(db_);
}

bool StatsDatabase::appendChessMove(int64_t userId,
                                    const ChessMoveLogInput &input) {
  if (userId <= 0 || input.sessionId <= 0 || input.uci.empty()) {
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return false;
  }
  SqliteStatement logStmt(
      db_, "INSERT INTO chess_move_logs "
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
    SqliteStatement updAnalysis(db_, "UPDATE chess_sessions SET "
                                     "analysis_moves = analysis_moves + 1, "
                                     "total_think_ms = total_think_ms + ?, "
                                     "hints_used = hints_used + ?, "
                                     "updated_at = CURRENT_TIMESTAMP "
                                     "WHERE id = ? AND user_id = ?;");
    if (updAnalysis.isValid()) {
      updAnalysis.bind(1, input.thinkTimeMs > 0 ? input.thinkTimeMs : 0);
      updAnalysis.bind(2, static_cast<int64_t>(input.hintUsed ? 1 : 0));
      updAnalysis.bind(3, input.sessionId);
      updAnalysis.bind(4, userId);
      updAnalysis.stepResult();
    }
    return true;
  }
  SqliteStatement updSession(db_, "UPDATE chess_sessions SET "
                                  "uci_moves = ?, "
                                  "san_moves = ?, "
                                  "moves_count = ?, "
                                  "move_score = MAX(0, move_score + ?), "
                                  "total_think_ms = total_think_ms + ?, "
                                  "hints_used = hints_used + ?, "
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
  updSession.bind(6, static_cast<int64_t>(input.hintUsed ? 1 : 0));
  updSession.bind(7, input.sessionId);
  updSession.bind(8, userId);
  return updSession.stepResult() == SQLITE_DONE;
}

bool StatsDatabase::updateChessMoveEval(int64_t userId, int64_t sessionId,
                                        int ply, int evalCp, int cpLoss,
                                        int movePoints,
                                        const std::string &quality) {
  if (userId <= 0 || sessionId <= 0 || ply <= 0) {
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return false;
  }
  SqliteStatement updLog(
      db_,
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
      db_, "UPDATE chess_sessions SET "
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

bool StatsDatabase::finishChessSession(int64_t userId, int64_t sessionId,
                                       const std::string &result, int64_t score,
                                       int movesCount,
                                       const std::string &uciMoves,
                                       const std::string &sanMoves) {
  if (userId <= 0 || result.empty()) {
    return false;
  }
  std::string normalizedResult = result;
  if (normalizedResult == "RESIGN") {
    normalizedResult = "LOSS";
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return false;
  }
  std::string playerColor = "w";
  int level = 1;
  if (sessionId > 0) {
    SqliteStatement readSess(db_,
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
    SqliteStatement finishStmt(db_, "UPDATE chess_sessions SET "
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
      db_, "INSERT INTO chess_games (user_id, level, player_color, result, "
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

bool StatsDatabase::abandonChessSession(int64_t userId, int64_t sessionId) {
  if (userId <= 0) {
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return false;
  }
  if (sessionId > 0) {
    SqliteStatement stmt(db_,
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
  SqliteStatement stmt(db_, "UPDATE chess_sessions SET status = 'ABANDONED', "
                            "updated_at = CURRENT_TIMESTAMP "
                            "WHERE user_id = ? AND status = 'ACTIVE';");
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, userId);
  return stmt.stepResult() == SQLITE_DONE;
}

nlohmann::json StatsDatabase::getActiveChessSession(int64_t userId) {
  nlohmann::json out = nullptr;
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_ || userId <= 0) {
    return out;
  }
  SqliteStatement stmt(
      db_, "SELECT id, level, player_color, moves_count, uci_moves, san_moves, "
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
    SqliteStatement evalStmt(db_, "SELECT ply, quality, move_points, cp_loss "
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

nlohmann::json StatsDatabase::getUserChessStats(int64_t userId) {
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
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_ || userId <= 0) {
    return stats;
  }
  SqliteStatement gameStmt(
      db_, "SELECT COUNT(*), "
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
      db_,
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

nlohmann::json StatsDatabase::getUserChessGames(int64_t userId, int limit) {
  nlohmann::json list = nlohmann::json::array();
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return list;
  }
  SqliteStatement stmt(
      db_, "SELECT id, level, player_color, result, score, moves_count, "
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

nlohmann::json StatsDatabase::getUserGameStats(int64_t userId,
                                               const std::string &gameId) {
  nlohmann::json result = {{"game_id", gameId},
                           {"best_score", 0},
                           {"best_level", 1},
                           {"best_lines", 0},
                           {"games_played", 0}};
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return result;
  }
  SqliteStatement stmt(
      db_, "SELECT COALESCE(MAX(score), 0), COALESCE(MAX(level), 1), "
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

nlohmann::json StatsDatabase::getAllUserStats(int64_t userId) {
  nlohmann::json list = nlohmann::json::array();
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return list;
  }
  SqliteStatement stmt(
      db_, "SELECT g.id, g.title, "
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

nlohmann::json StatsDatabase::getUserHistory(int64_t userId, int limit) {
  nlohmann::json list = nlohmann::json::array();
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return list;
  }
  SqliteStatement stmt(
      db_, "SELECT s.id, s.game_id, g.title, s.score, s.level, s.lines, "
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

nlohmann::json StatsDatabase::getLeaderboard(const std::string &gameId,
                                             int limit) {
  nlohmann::json list = nlohmann::json::array();
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return list;
  }
  SqliteStatement stmt(
      db_, "SELECT u.username, MAX(s.score) AS top_score, MAX(s.level) AS "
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

int64_t StatsDatabase::createPvpChallenge(int64_t fromUserId, int64_t toUserId,
                                          const std::string &challengerColor,
                                          std::string &errorOut) {
  if (fromUserId <= 0 || toUserId <= 0 || fromUserId == toUserId) {
    errorOut = "Некорректный получатель вызова";
    return 0;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    errorOut = "База данных недоступна";
    return 0;
  }
  SqliteStatement userCheck(db_, "SELECT 1 FROM users WHERE id = ? LIMIT 1;");
  if (!userCheck.isValid()) {
    errorOut = "Ошибка запроса";
    return 0;
  }
  userCheck.bind(1, toUserId);
  if (!userCheck.step()) {
    errorOut = "Пользователь не найден";
    return 0;
  }
  SqliteStatement dupCheck(
      db_, "SELECT id FROM chess_pvp_challenges "
           "WHERE from_user_id = ? AND to_user_id = ? AND status = 'PENDING' "
           "LIMIT 1;");
  if (dupCheck.isValid()) {
    dupCheck.bind(1, fromUserId);
    dupCheck.bind(2, toUserId);
    if (dupCheck.step()) {
      return dupCheck.getInt64(0);
    }
  }
  SqliteStatement activeMatchCheck(
      db_, "SELECT 1 FROM chess_pvp_matches "
           "WHERE status = 'ACTIVE' AND "
           "((white_user_id = ? AND black_user_id = ?) OR "
           " (white_user_id = ? AND black_user_id = ?)) LIMIT 1;");
  if (activeMatchCheck.isValid()) {
    activeMatchCheck.bind(1, fromUserId);
    activeMatchCheck.bind(2, toUserId);
    activeMatchCheck.bind(3, toUserId);
    activeMatchCheck.bind(4, fromUserId);
    if (activeMatchCheck.step()) {
      errorOut = "У вас уже идёт активная партия с этим игроком";
      return 0;
    }
  }
  SqliteStatement ins(db_,
                      "INSERT INTO chess_pvp_challenges "
                      "(from_user_id, to_user_id, challenger_color, status) "
                      "VALUES (?, ?, ?, 'PENDING');");
  if (!ins.isValid()) {
    errorOut = "Не удалось создать вызов";
    return 0;
  }
  ins.bind(1, fromUserId);
  ins.bind(2, toUserId);
  ins.bind(3, challengerColor == "b" ? "b" : "w");
  if (ins.stepResult() != SQLITE_DONE) {
    errorOut = "Не удалось сохранить вызов";
    return 0;
  }
  return sqlite3_last_insert_rowid(db_);
}

nlohmann::json StatsDatabase::respondPvpChallenge(int64_t userId,
                                                  int64_t challengeId,
                                                  bool accept,
                                                  std::string &errorOut) {
  nlohmann::json matchOut = nullptr;
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_ || userId <= 0 || challengeId <= 0) {
    errorOut = "Некорректные параметры";
    return matchOut;
  }
  SqliteStatement sel(
      db_, "SELECT from_user_id, to_user_id, challenger_color, status "
           "FROM chess_pvp_challenges WHERE id = ? LIMIT 1;");
  if (!sel.isValid()) {
    errorOut = "Ошибка запроса";
    return matchOut;
  }
  sel.bind(1, challengeId);
  if (!sel.step()) {
    errorOut = "Вызов не найден";
    return matchOut;
  }
  int64_t fromUserId = sel.getInt64(0);
  int64_t toUserId = sel.getInt64(1);
  std::string challengerColor = sel.getText(2);
  std::string status = sel.getText(3);
  if (toUserId != userId) {
    errorOut = "Нет прав на ответ по этому вызову";
    return matchOut;
  }
  if (status != "PENDING") {
    errorOut = "Вызов уже обработан";
    return matchOut;
  }
  SqliteStatement upd(
      db_, "UPDATE chess_pvp_challenges SET status = ? WHERE id = ?;");
  if (!upd.isValid()) {
    errorOut = "Ошибка обновления вызова";
    return matchOut;
  }
  upd.bind(1, accept ? "ACCEPTED" : "DECLINED");
  upd.bind(2, challengeId);
  if (upd.stepResult() != SQLITE_DONE) {
    errorOut = "Не удалось обновить статус вызова";
    return matchOut;
  }
  if (!accept) {
    return matchOut;
  }
  int64_t whiteUserId = challengerColor == "b" ? toUserId : fromUserId;
  int64_t blackUserId = challengerColor == "b" ? fromUserId : toUserId;
  SqliteStatement createMatch(db_,
                              "INSERT INTO chess_pvp_matches "
                              "(white_user_id, black_user_id, turn, status) "
                              "VALUES (?, ?, 'w', 'ACTIVE');");
  if (!createMatch.isValid()) {
    errorOut = "Не удалось создать партию";
    return matchOut;
  }
  createMatch.bind(1, whiteUserId);
  createMatch.bind(2, blackUserId);
  if (createMatch.stepResult() != SQLITE_DONE) {
    errorOut = "Ошибка сохранения партии";
    return matchOut;
  }
  int64_t matchId = sqlite3_last_insert_rowid(db_);
  return fetchPvpMatchLocked(matchId);
}

nlohmann::json StatsDatabase::getPvpState(int64_t userId) {
  nlohmann::json incoming = nlohmann::json::array();
  nlohmann::json activeMatches = nlohmann::json::array();
  nlohmann::json finishedMatches = nlohmann::json::array();
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_ || userId <= 0) {
    return {{"incoming", incoming},
            {"active_matches", activeMatches},
            {"finished_matches", finishedMatches}};
  }
  SqliteStatement chStmt(
      db_,
      "SELECT c.id, c.from_user_id, u1.username, c.to_user_id, u2.username, "
      "c.challenger_color, datetime(c.created_at, 'localtime') "
      "FROM chess_pvp_challenges c "
      "JOIN users u1 ON u1.id = c.from_user_id "
      "JOIN users u2 ON u2.id = c.to_user_id "
      "WHERE c.to_user_id = ? AND c.status = 'PENDING' "
      "ORDER BY c.id DESC;");
  if (chStmt.isValid()) {
    chStmt.bind(1, userId);
    while (chStmt.step()) {
      incoming.push_back({{"id", chStmt.getInt64(0)},
                          {"from_user_id", chStmt.getInt64(1)},
                          {"from_username", chStmt.getText(2)},
                          {"to_user_id", chStmt.getInt64(3)},
                          {"to_username", chStmt.getText(4)},
                          {"challenger_color", chStmt.getText(5)},
                          {"created_at", chStmt.getText(6)}});
    }
  }
  SqliteStatement mStmt(
      db_, "SELECT m.id, m.white_user_id, uw.username, m.black_user_id, "
           "ub.username, "
           "m.uci_moves, m.san_moves, m.turn, m.status, m.winner_color, "
           "datetime(m.updated_at, 'localtime') "
           "FROM chess_pvp_matches m "
           "JOIN users uw ON uw.id = m.white_user_id "
           "JOIN users ub ON ub.id = m.black_user_id "
           "WHERE (m.white_user_id = ? OR m.black_user_id = ?) AND ("
           "  m.status = 'ACTIVE' OR "
           "  (m.status = 'FINISHED' AND m.updated_at >= datetime('now', '-30 "
           "seconds'))"
           ") "
           "ORDER BY m.updated_at DESC, m.id DESC;");
  if (mStmt.isValid()) {
    mStmt.bind(1, userId);
    mStmt.bind(2, userId);
    while (mStmt.step()) {
      nlohmann::json item = {{"id", mStmt.getInt64(0)},
                             {"white_user_id", mStmt.getInt64(1)},
                             {"white_username", mStmt.getText(2)},
                             {"black_user_id", mStmt.getInt64(3)},
                             {"black_username", mStmt.getText(4)},
                             {"uci_moves", mStmt.getText(5)},
                             {"san_moves", mStmt.getText(6)},
                             {"turn", mStmt.getText(7)},
                             {"status", mStmt.getText(8)},
                             {"winner_color", mStmt.getText(9)},
                             {"updated_at", mStmt.getText(10)}};
      if (mStmt.getText(8) == "ACTIVE") {
        activeMatches.push_back(std::move(item));
      } else {
        finishedMatches.push_back(std::move(item));
      }
    }
  }
  return {{"incoming", incoming},
          {"active_matches", activeMatches},
          {"finished_matches", finishedMatches}};
}

nlohmann::json StatsDatabase::submitPvpMove(int64_t userId, int64_t matchId,
                                            const std::string &uciMoves,
                                            const std::string &sanMoves,
                                            const std::string &nextTurn,
                                            const std::string &finishedResult,
                                            std::string &errorOut) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_ || userId <= 0 || matchId <= 0) {
    errorOut = "Некорректные данные хода";
    return nullptr;
  }
  SqliteStatement sel(db_, "SELECT white_user_id, black_user_id, turn, status "
                           "FROM chess_pvp_matches WHERE id = ? LIMIT 1;");
  if (!sel.isValid()) {
    errorOut = "Ошибка запроса";
    return nullptr;
  }
  sel.bind(1, matchId);
  if (!sel.step()) {
    errorOut = "Партия не найдена";
    return nullptr;
  }
  int64_t whiteUserId = sel.getInt64(0);
  int64_t blackUserId = sel.getInt64(1);
  std::string currentTurn = sel.getText(2);
  std::string status = sel.getText(3);
  if (status != "ACTIVE") {
    errorOut = "Партия уже завершена";
    return nullptr;
  }
  if ((currentTurn == "w" && userId != whiteUserId) ||
      (currentTurn == "b" && userId != blackUserId)) {
    errorOut = "Сейчас не ваш ход";
    return nullptr;
  }
  std::string nextStatus = "ACTIVE";
  std::string winnerColor;
  if (finishedResult == "WIN") {
    nextStatus = "FINISHED";
    winnerColor = currentTurn;
  } else if (finishedResult == "LOSS") {
    nextStatus = "FINISHED";
    winnerColor = currentTurn == "w" ? "b" : "w";
  } else if (finishedResult == "DRAW") {
    nextStatus = "FINISHED";
    winnerColor = "DRAW";
  }
  std::string normalizedNextTurn = nextTurn == "b" ? "b" : "w";
  SqliteStatement upd(db_, "UPDATE chess_pvp_matches SET "
                           "uci_moves = ?, san_moves = ?, turn = ?, "
                           "status = ?, winner_color = ?, "
                           "updated_at = CURRENT_TIMESTAMP "
                           "WHERE id = ?;");
  if (!upd.isValid()) {
    errorOut = "Ошибка сохранения хода";
    return nullptr;
  }
  upd.bind(1, uciMoves);
  upd.bind(2, sanMoves);
  upd.bind(3, normalizedNextTurn);
  upd.bind(4, nextStatus);
  upd.bind(5, winnerColor);
  upd.bind(6, matchId);
  if (upd.stepResult() != SQLITE_DONE) {
    errorOut = "Не удалось записать ход";
    return nullptr;
  }
  if (nextStatus == "FINISHED") {
    recordPvpFinishedGamesLocked(whiteUserId, blackUserId, winnerColor,
                                 uciMoves, sanMoves);
  }
  return fetchPvpMatchLocked(matchId);
}

bool StatsDatabase::resignPvpMatch(int64_t userId, int64_t matchId) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_ || userId <= 0 || matchId <= 0) {
    return false;
  }
  SqliteStatement sel(
      db_, "SELECT white_user_id, black_user_id, uci_moves, san_moves, status "
           "FROM chess_pvp_matches WHERE id = ? LIMIT 1;");
  if (!sel.isValid()) {
    return false;
  }
  sel.bind(1, matchId);
  if (!sel.step()) {
    return false;
  }
  int64_t whiteUserId = sel.getInt64(0);
  int64_t blackUserId = sel.getInt64(1);
  std::string uciMoves = sel.getText(2);
  std::string sanMoves = sel.getText(3);
  std::string status = sel.getText(4);
  if (status != "ACTIVE" || (userId != whiteUserId && userId != blackUserId)) {
    return false;
  }
  std::string winnerColor = userId == whiteUserId ? "b" : "w";
  SqliteStatement upd(db_, "UPDATE chess_pvp_matches SET "
                           "status = 'FINISHED', winner_color = ?, "
                           "updated_at = CURRENT_TIMESTAMP "
                           "WHERE id = ?;");
  if (!upd.isValid()) {
    return false;
  }
  upd.bind(1, winnerColor);
  upd.bind(2, matchId);
  if (upd.stepResult() != SQLITE_DONE) {
    return false;
  }
  recordPvpFinishedGamesLocked(whiteUserId, blackUserId, winnerColor, uciMoves,
                               sanMoves);
  return true;
}

nlohmann::json StatsDatabase::fetchPvpMatchLocked(int64_t matchId) {
  SqliteStatement stmt(
      db_, "SELECT m.id, m.white_user_id, uw.username, m.black_user_id, "
           "ub.username, "
           "m.uci_moves, m.san_moves, m.turn, m.status, m.winner_color, "
           "datetime(m.updated_at, 'localtime') "
           "FROM chess_pvp_matches m "
           "JOIN users uw ON uw.id = m.white_user_id "
           "JOIN users ub ON ub.id = m.black_user_id "
           "WHERE m.id = ? LIMIT 1;");
  if (!stmt.isValid()) {
    return nullptr;
  }
  stmt.bind(1, matchId);
  if (!stmt.step()) {
    return nullptr;
  }
  return {{"id", stmt.getInt64(0)},
          {"white_user_id", stmt.getInt64(1)},
          {"white_username", stmt.getText(2)},
          {"black_user_id", stmt.getInt64(3)},
          {"black_username", stmt.getText(4)},
          {"uci_moves", stmt.getText(5)},
          {"san_moves", stmt.getText(6)},
          {"turn", stmt.getText(7)},
          {"status", stmt.getText(8)},
          {"winner_color", stmt.getText(9)},
          {"updated_at", stmt.getText(10)}};
}

void StatsDatabase::recordPvpFinishedGamesLocked(int64_t whiteUserId,
                                                 int64_t blackUserId,
                                                 const std::string &winnerColor,
                                                 const std::string &uciMoves,
                                                 const std::string &sanMoves) {
  std::istringstream iss(uciMoves);
  std::string tok;
  int plies = 0;
  while (iss >> tok) {
    plies += 1;
  }
  if (plies == 0) {
    return;
  }
  int movesCount = (plies + 1) / 2;
  std::string whiteRes =
      winnerColor == "DRAW" ? "DRAW" : (winnerColor == "w" ? "WIN" : "LOSS");
  std::string blackRes =
      winnerColor == "DRAW" ? "DRAW" : (winnerColor == "b" ? "WIN" : "LOSS");
  const std::vector<std::tuple<int64_t, std::string, std::string>> rows = {
      {whiteUserId, "w", whiteRes}, {blackUserId, "b", blackRes}};
  for (const auto &[uid, col, res] : rows) {
    SqliteStatement stmt(
        db_, "INSERT INTO chess_games (user_id, level, player_color, result, "
             "score, moves_count, uci_moves, san_moves) "
             "VALUES (?, -1, ?, ?, 0, ?, ?, ?);");
    if (stmt.isValid()) {
      stmt.bind(1, uid);
      stmt.bind(2, col);
      stmt.bind(3, res);
      stmt.bind(4, static_cast<int64_t>(movesCount));
      stmt.bind(5, uciMoves);
      stmt.bind(6, sanMoves);
      stmt.stepResult();
    }
  }
}

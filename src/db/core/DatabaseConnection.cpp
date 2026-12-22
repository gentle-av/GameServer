#include "db/core/DatabaseConnection.h"
#include "db/core/SqliteStatement.h"
#include <filesystem>
#include <utility>
#include <vector>

DatabaseConnection::DatabaseConnection(const std::string &dbPath) {
  std::filesystem::path path(dbPath);
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path());
  }
  if (sqlite3_open(dbPath.c_str(), &db) == SQLITE_OK) {
    if (initSchema()) {
      migrateSchema();
      seedGames();
    }
  } else if (db) {
    sqlite3_close(db);
    db = nullptr;
  }
}

DatabaseConnection::~DatabaseConnection() {
  std::lock_guard<std::mutex> guard(mutex);
  if (db) {
    sqlite3_close(db);
    db = nullptr;
  }
}

bool DatabaseConnection::isOpen() const {
  std::lock_guard<std::mutex> guard(mutex);
  return db != nullptr;
}

sqlite3 *DatabaseConnection::handle() const { return db; }

std::unique_lock<std::mutex> DatabaseConnection::lock() const {
  return std::unique_lock<std::mutex>(mutex);
}

int64_t DatabaseConnection::lastInsertRowId() const {
  return db ? sqlite3_last_insert_rowid(db) : 0;
}

bool DatabaseConnection::initSchema() {
  const char *sql =
      "CREATE TABLE IF NOT EXISTS users ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "username TEXT UNIQUE NOT NULL, "
      "password_hash TEXT NOT NULL, "
      "salt TEXT NOT NULL, "
      "created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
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
      "chess_pvp_matches(status, white_user_id, black_user_id, id DESC);"
      "CREATE TABLE IF NOT EXISTS chess_puzzle_bank ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "category TEXT NOT NULL, "
      "player_color TEXT NOT NULL DEFAULT 'w', "
      "fen TEXT UNIQUE NOT NULL, "
      "solution_uci TEXT NOT NULL, "
      "theme_hint TEXT NOT NULL DEFAULT '', "
      "rating INTEGER NOT NULL DEFAULT 800, "
      "created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_puzzle_bank_category ON "
      "chess_puzzle_bank(category, id);"
      "CREATE TABLE IF NOT EXISTS user_chess_puzzle_progress ("
      "user_id INTEGER NOT NULL, "
      "puzzle_id INTEGER NOT NULL, "
      "solved_count INTEGER NOT NULL DEFAULT 0, "
      "failed_count INTEGER NOT NULL DEFAULT 0, "
      "updated_at DATETIME DEFAULT CURRENT_TIMESTAMP, "
      "PRIMARY KEY(user_id, puzzle_id)"
      ");"
      "CREATE TABLE IF NOT EXISTS user_chess_ratings ("
      "user_id INTEGER PRIMARY KEY, "
      "bot_elo INTEGER NOT NULL DEFAULT 800, "
      "pvp_elo INTEGER NOT NULL DEFAULT 800, "
      "puzzle_elo INTEGER NOT NULL DEFAULT 800, "
      "updated_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE TABLE IF NOT EXISTS chess_hint_logs ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "session_id INTEGER NOT NULL, "
      "user_id INTEGER NOT NULL, "
      "ply INTEGER NOT NULL DEFAULT 0, "
      "side TEXT NOT NULL DEFAULT 'w', "
      "advice TEXT NOT NULL DEFAULT '', "
      "created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_chess_hint_logs_session ON "
      "chess_hint_logs(user_id, session_id);";
  char *errMsg = nullptr;
  int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
  if (errMsg) {
    sqlite3_free(errMsg);
  }
  return rc == SQLITE_OK;
}

void DatabaseConnection::migrateSchema() {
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
      "'';",
      "DROP TABLE IF EXISTS chess_puzzles;",
      "ALTER TABLE chess_puzzle_bank ADD COLUMN motif TEXT NOT NULL DEFAULT "
      "'';",
      "DELETE FROM user_chess_puzzle_progress WHERE puzzle_id IN ("
      "SELECT id FROM chess_puzzle_bank WHERE motif = '' OR motif LIKE "
      "'MATE_%' OR motif LIKE 'WIN_PIECE_%');",
      "DELETE FROM chess_puzzle_bank WHERE motif = '' OR motif LIKE 'MATE_%' "
      "OR motif LIKE 'WIN_PIECE_%';"};
  for (const auto &sql : alters) {
    char *errMsg = nullptr;
    sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg);
    if (errMsg) {
      sqlite3_free(errMsg);
    }
  }
}

void DatabaseConnection::seedGames() {
  const std::vector<std::pair<std::string, std::string>> games = {
      {"snake", "Змейка"},
      {"tetris", "Тетрис"},
      {"dungeon", "Подземелье"},
      {"arrows", "Стрелки"},
      {"chess", "Шахматы"}};
  for (const auto &[id, title] : games) {
    SqliteStatement stmt(
        db, "INSERT OR IGNORE INTO games (id, title) VALUES (?, ?);");
    if (stmt.isValid()) {
      stmt.bind(1, id);
      stmt.bind(2, title);
      stmt.stepResult();
    }
  }
}

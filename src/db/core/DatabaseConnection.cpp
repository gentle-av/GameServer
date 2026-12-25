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
  const char *sql = R"SQL(
  PRAGMA foreign_keys = ON;
  CREATE TABLE IF NOT EXISTS users (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  username TEXT NOT NULL UNIQUE,
  password_hash TEXT NOT NULL,
  salt TEXT NOT NULL,
  created_at TEXT NOT NULL DEFAULT (datetime('now'))
  );
  CREATE TABLE IF NOT EXISTS games (
  id TEXT PRIMARY KEY,
  title TEXT NOT NULL
  );
  CREATE TABLE IF NOT EXISTS game_stats (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id INTEGER NOT NULL,
  game_id TEXT NOT NULL,
  score INTEGER NOT NULL DEFAULT 0,
  level INTEGER NOT NULL DEFAULT 1,
  lines INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
  FOREIGN KEY (game_id) REFERENCES games(id) ON DELETE CASCADE
  );
  CREATE TABLE IF NOT EXISTS chess_sessions (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id INTEGER NOT NULL,
  mode TEXT NOT NULL DEFAULT 'ai',
  level INTEGER NOT NULL DEFAULT 1,
  player_color TEXT NOT NULL DEFAULT 'white',
  fen TEXT NOT NULL DEFAULT '',
  status TEXT NOT NULL DEFAULT 'active',
  result TEXT NOT NULL DEFAULT '',
  moves_count INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  updated_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
  );
  CREATE TABLE IF NOT EXISTS chess_move_logs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  session_id INTEGER NOT NULL,
  move_number INTEGER NOT NULL,
  san TEXT NOT NULL,
  uci TEXT NOT NULL,
  fen_after TEXT NOT NULL DEFAULT '',
  think_ms INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (session_id) REFERENCES chess_sessions(id) ON DELETE CASCADE
  );
  CREATE TABLE IF NOT EXISTS chess_ratings (
  user_id INTEGER PRIMARY KEY,
  rating INTEGER NOT NULL DEFAULT 1200,
  games_played INTEGER NOT NULL DEFAULT 0,
  wins INTEGER NOT NULL DEFAULT 0,
  losses INTEGER NOT NULL DEFAULT 0,
  draws INTEGER NOT NULL DEFAULT 0,
  updated_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
  );
  CREATE TABLE IF NOT EXISTS go_sessions (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id INTEGER NOT NULL,
  board_size INTEGER NOT NULL DEFAULT 9,
  level INTEGER NOT NULL DEFAULT 3,
  komi REAL NOT NULL DEFAULT 6.5,
  player_color TEXT NOT NULL DEFAULT 'black',
  two_players INTEGER NOT NULL DEFAULT 0,
  status TEXT NOT NULL DEFAULT 'active',
  winner TEXT NOT NULL DEFAULT '',
  score_text TEXT NOT NULL DEFAULT '',
  black_captures INTEGER NOT NULL DEFAULT 0,
  white_captures INTEGER NOT NULL DEFAULT 0,
  moves_count INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  updated_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
  );
  CREATE TABLE IF NOT EXISTS go_move_logs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  session_id INTEGER NOT NULL,
  move_number INTEGER NOT NULL,
  color TEXT NOT NULL,
  vertex TEXT NOT NULL,
  captured_count INTEGER NOT NULL DEFAULT 0,
  think_ms INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (session_id) REFERENCES go_sessions(id) ON DELETE CASCADE
  );
  CREATE INDEX IF NOT EXISTS idx_game_stats_game_score ON game_stats(game_id, score DESC);
  CREATE INDEX IF NOT EXISTS idx_chess_sessions_user ON chess_sessions(user_id, updated_at DESC);
  CREATE INDEX IF NOT EXISTS idx_chess_moves_session ON chess_move_logs(session_id, move_number ASC);
  CREATE INDEX IF NOT EXISTS idx_go_sessions_user ON go_sessions(user_id, updated_at DESC);
  CREATE INDEX IF NOT EXISTS idx_go_moves_session ON go_move_logs(session_id, move_number ASC);
  )SQL";
  char *errMsg = nullptr;
  int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
  if (rc != SQLITE_OK) {
    if (errMsg != nullptr) {
      sqlite3_free(errMsg);
    }
    return false;
  }
  return true;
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
      {"snake", "Змейка"},   {"tetris", "Тетрис"}, {"dungeon", "Подземелье"},
      {"arrows", "Стрелки"}, {"chess", "Шахматы"}, {"go", "Го"}};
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

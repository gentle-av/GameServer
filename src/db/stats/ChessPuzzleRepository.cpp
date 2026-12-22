#include "db/stats/ChessPuzzleRepository.h"
#include "db/core/SqliteStatement.h"
#include <utility>

ChessPuzzleRepository::ChessPuzzleRepository(
    std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

int ChessPuzzleRepository::countByCategory(const std::string &category) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return 0;
  }
  SqliteStatement stmt(
      handle, "SELECT COUNT(*) FROM chess_puzzle_bank WHERE category = ?;");
  if (!stmt.isValid()) {
    return 0;
  }
  stmt.bind(1, category);
  if (stmt.step()) {
    return static_cast<int>(stmt.getInt64(0));
  }
  return 0;
}

int ChessPuzzleRepository::saveBankPuzzles(
    const std::vector<GeneratedPuzzleCandidate> &items) {
  if (items.empty()) {
    return 0;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return 0;
  }
  int inserted = 0;
  for (const auto &item : items) {
    if (!item.motif.empty()) {
      SqliteStatement dupCheck(handle, "SELECT COUNT(*) FROM chess_puzzle_bank "
                                       "WHERE category = ? AND motif = ?;");
      if (dupCheck.isValid()) {
        dupCheck.bind(1, item.phase);
        dupCheck.bind(2, item.motif);
        if (dupCheck.step() && dupCheck.getInt64(0) >= 2) {
          continue;
        }
      }
    }
    SqliteStatement stmt(handle, "INSERT OR IGNORE INTO chess_puzzle_bank "
                                 "(category, motif, player_color, fen, "
                                 "solution_uci, theme_hint, rating) "
                                 "VALUES (?, ?, ?, ?, ?, ?, ?);");
    if (!stmt.isValid()) {
      continue;
    }
    stmt.bind(1, item.phase);
    stmt.bind(2, item.motif);
    stmt.bind(3, item.playerColor);
    stmt.bind(4, item.initialUciMoves);
    stmt.bind(5, item.solutionUci);
    stmt.bind(6, item.themeHint);
    stmt.bind(7, static_cast<int64_t>(item.rating));
    if (stmt.stepResult() == SQLITE_DONE && sqlite3_changes(handle) > 0) {
      inserted += 1;
    }
  }
  return inserted;
}

nlohmann::json ChessPuzzleRepository::getNextPuzzle(int64_t userId,
                                                    const std::string &category,
                                                    int64_t excludeId) {
  nlohmann::json out = nullptr;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return out;
  }
  std::string lastMotif;
  if (excludeId > 0) {
    SqliteStatement mStmt(
        handle, "SELECT motif FROM chess_puzzle_bank WHERE id = ? LIMIT 1;");
    if (mStmt.isValid()) {
      mStmt.bind(1, excludeId);
      if (mStmt.step()) {
        lastMotif = mStmt.getText(0);
      }
    }
  }
  bool filterCat = (category == "MATE_1" || category == "MATE_2" ||
                    category == "MATE_3" || category == "WIN_PIECE");
  std::string sql =
      "SELECT b.id, b.category, b.player_color, b.fen, b.solution_uci, "
      "b.theme_hint, b.rating, COALESCE(p.solved_count, 0), "
      "COALESCE(p.failed_count, 0) "
      "FROM chess_puzzle_bank b "
      "LEFT JOIN user_chess_puzzle_progress p "
      "ON p.puzzle_id = b.id AND p.user_id = ? "
      "WHERE 1 = 1 ";
  if (filterCat) {
    sql += "AND b.category = ? ";
  }
  sql += "ORDER BY "
         "CASE WHEN b.id = ? THEN 1 ELSE 0 END ASC, "
         "COALESCE(p.solved_count, 0) ASC, "
         "CASE WHEN b.motif = ? THEN 1 ELSE 0 END ASC, "
         "COALESCE(p.failed_count, 0) ASC, "
         "RANDOM() LIMIT 1;";
  SqliteStatement stmt(handle, sql);
  if (!stmt.isValid()) {
    return out;
  }
  int idx = 1;
  stmt.bind(idx++, userId);
  if (filterCat) {
    stmt.bind(idx++, category);
  }
  stmt.bind(idx++, excludeId);
  stmt.bind(idx++, lastMotif);
  if (stmt.step()) {
    out = {
        {"id", stmt.getInt64(0)},          {"phase", stmt.getText(1)},
        {"player_color", stmt.getText(2)}, {"fen", stmt.getText(3)},
        {"solution_uci", stmt.getText(4)}, {"theme_hint", stmt.getText(5)},
        {"rating", stmt.getInt64(6)},      {"solved_count", stmt.getInt64(7)},
        {"failed_count", stmt.getInt64(8)}};
  }
  return out;
}

int ChessPuzzleRepository::getPuzzleRating(int64_t puzzleId) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || puzzleId <= 0) {
    return 800;
  }
  SqliteStatement stmt(
      handle, "SELECT rating FROM chess_puzzle_bank WHERE id = ? LIMIT 1;");
  if (stmt.isValid()) {
    stmt.bind(1, puzzleId);
    if (stmt.step()) {
      return static_cast<int>(stmt.getInt64(0));
    }
  }
  return 800;
}

bool ChessPuzzleRepository::recordAttempt(int64_t userId, int64_t puzzleId,
                                          bool solved) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0 || puzzleId <= 0) {
    return false;
  }
  SqliteStatement ins(
      handle,
      "INSERT OR IGNORE INTO user_chess_puzzle_progress "
      "(user_id, puzzle_id, solved_count, failed_count) VALUES (?, ?, 0, 0);");
  if (ins.isValid()) {
    ins.bind(1, userId);
    ins.bind(2, puzzleId);
    ins.stepResult();
  }
  std::string sql = solved ? "UPDATE user_chess_puzzle_progress SET "
                             "solved_count = solved_count + 1, "
                             "updated_at = CURRENT_TIMESTAMP "
                             "WHERE user_id = ? AND puzzle_id = ?;"
                           : "UPDATE user_chess_puzzle_progress SET "
                             "failed_count = failed_count + 1, "
                             "updated_at = CURRENT_TIMESTAMP "
                             "WHERE user_id = ? AND puzzle_id = ?;";
  SqliteStatement upd(handle, sql);
  if (!upd.isValid()) {
    return false;
  }
  upd.bind(1, userId);
  upd.bind(2, puzzleId);
  return upd.stepResult() == SQLITE_DONE;
}

int ChessPuzzleRepository::getSolvedCount(int64_t userId) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return 0;
  }
  SqliteStatement stmt(handle,
                       "SELECT COUNT(*) FROM user_chess_puzzle_progress "
                       "WHERE user_id = ? AND solved_count > 0;");
  if (stmt.isValid()) {
    stmt.bind(1, userId);
    if (stmt.step()) {
      return static_cast<int>(stmt.getInt64(0));
    }
  }
  return 0;
}

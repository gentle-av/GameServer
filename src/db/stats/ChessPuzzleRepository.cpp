#include "db/stats/ChessPuzzleRepository.h"
#include "db/core/SqliteStatement.h"
#include <utility>

ChessPuzzleRepository::ChessPuzzleRepository(
    std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

std::vector<StoredChessGameRow>
ChessPuzzleRepository::getGamesForScan(int64_t userId, int limit) {
  std::vector<StoredChessGameRow> rows;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return rows;
  }
  SqliteStatement stmt(
      handle,
      "SELECT id, level, player_color, uci_moves FROM chess_games "
      "WHERE user_id = ? AND moves_count >= 4 "
      "AND id NOT IN (SELECT DISTINCT source_game_id FROM chess_puzzles WHERE "
      "user_id = ?) "
      "ORDER BY id DESC LIMIT ?;");
  if (!stmt.isValid()) {
    return rows;
  }
  stmt.bind(1, userId);
  stmt.bind(2, userId);
  stmt.bind(3, static_cast<int64_t>(limit));
  while (stmt.step()) {
    StoredChessGameRow row;
    row.id = stmt.getInt64(0);
    row.level = static_cast<int>(stmt.getInt64(1));
    row.playerColor = stmt.getText(2);
    row.uciMoves = stmt.getText(3);
    rows.push_back(std::move(row));
  }
  return rows;
}

int ChessPuzzleRepository::saveGeneratedPuzzles(
    int64_t userId, const std::vector<GeneratedPuzzleCandidate> &items) {
  if (userId <= 0 || items.empty()) {
    return 0;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return 0;
  }
  int inserted = 0;
  for (const auto &item : items) {
    SqliteStatement stmt(
        handle,
        "INSERT OR IGNORE INTO chess_puzzles "
        "(user_id, source_game_id, ply, phase, player_color, "
        "initial_uci_moves, solution_uci, theme_hint, eval_cp, cp_advantage, "
        "rating) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
    if (!stmt.isValid()) {
      continue;
    }
    stmt.bind(1, userId);
    stmt.bind(2, item.sourceGameId);
    stmt.bind(3, static_cast<int64_t>(item.ply));
    stmt.bind(4, item.phase);
    stmt.bind(5, item.playerColor);
    stmt.bind(6, item.initialUciMoves);
    stmt.bind(7, item.solutionUci);
    stmt.bind(8, item.themeHint);
    stmt.bind(9, static_cast<int64_t>(item.evalCp));
    stmt.bind(10, static_cast<int64_t>(item.cpAdvantage));
    stmt.bind(11, static_cast<int64_t>(item.rating));
    if (stmt.stepResult() == SQLITE_DONE && sqlite3_changes(handle) > 0) {
      inserted += 1;
    }
  }
  return inserted;
}

nlohmann::json ChessPuzzleRepository::getNextPuzzle(int64_t userId,
                                                    const std::string &phase,
                                                    int64_t excludeId) {
  nlohmann::json out = nullptr;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return out;
  }
  bool filterPhase =
      (phase == "OPENING" || phase == "MIDDLEGAME" || phase == "ENDGAME");
  std::string sql =
      "SELECT id, source_game_id, ply, phase, player_color, "
      "initial_uci_moves, solution_uci, theme_hint, rating, solved_count, "
      "failed_count FROM chess_puzzles WHERE user_id = ? AND id != ? ";
  if (filterPhase) {
    sql += "AND phase = ? ";
  }
  sql += "ORDER BY solved_count ASC, failed_count DESC, RANDOM() LIMIT 1;";
  SqliteStatement stmt(handle, sql);
  if (!stmt.isValid()) {
    return out;
  }
  stmt.bind(1, userId);
  stmt.bind(2, excludeId);
  if (filterPhase) {
    stmt.bind(3, phase);
  }
  if (!stmt.step() && excludeId > 0) {
    stmt.reset();
    stmt.bind(1, userId);
    stmt.bind(2, int64_t{0});
    if (filterPhase) {
      stmt.bind(3, phase);
    }
    if (!stmt.step()) {
      return out;
    }
  } else if (stmt.getInt64(0) == 0) {
    return out;
  }
  out = {{"id", stmt.getInt64(0)},
         {"source_game_id", stmt.getInt64(1)},
         {"ply", stmt.getInt64(2)},
         {"phase", stmt.getText(3)},
         {"player_color", stmt.getText(4)},
         {"initial_uci_moves", stmt.getText(5)},
         {"solution_uci", stmt.getText(6)},
         {"theme_hint", stmt.getText(7)},
         {"rating", stmt.getInt64(8)},
         {"solved_count", stmt.getInt64(9)},
         {"failed_count", stmt.getInt64(10)}};
  return out;
}

bool ChessPuzzleRepository::recordAttempt(int64_t userId, int64_t puzzleId,
                                          bool solved) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0 || puzzleId <= 0) {
    return false;
  }
  std::string sql =
      solved ? "UPDATE chess_puzzles SET solved_count = solved_count + 1 "
               "WHERE id = ? AND user_id = ?;"
             : "UPDATE chess_puzzles SET failed_count = failed_count + 1 "
               "WHERE id = ? AND user_id = ?;";
  SqliteStatement stmt(handle, sql);
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, puzzleId);
  stmt.bind(2, userId);
  return stmt.stepResult() == SQLITE_DONE;
}

nlohmann::json ChessPuzzleRepository::getSummary(int64_t userId) {
  nlohmann::json summary = {{"total", 0},
                            {"opening", 0},
                            {"middlegame", 0},
                            {"endgame", 0},
                            {"solved", 0}};
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return summary;
  }
  SqliteStatement stmt(
      handle,
      "SELECT COUNT(*), "
      "COALESCE(SUM(CASE WHEN phase = 'OPENING' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN phase = 'MIDDLEGAME' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN phase = 'ENDGAME' THEN 1 ELSE 0 END), 0), "
      "COALESCE(SUM(CASE WHEN solved_count > 0 THEN 1 ELSE 0 END), 0) "
      "FROM chess_puzzles WHERE user_id = ?;");
  if (stmt.isValid()) {
    stmt.bind(1, userId);
    if (stmt.step()) {
      summary["total"] = stmt.getInt64(0);
      summary["opening"] = stmt.getInt64(1);
      summary["middlegame"] = stmt.getInt64(2);
      summary["endgame"] = stmt.getInt64(3);
      summary["solved"] = stmt.getInt64(4);
    }
  }
  return summary;
}

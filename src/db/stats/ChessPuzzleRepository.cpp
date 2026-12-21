#include "db/stats/ChessPuzzleRepository.h"
#include "db/core/SqliteStatement.h"
#include <algorithm>
#include <sstream>
#include <utility>

ChessPuzzleRepository::ChessPuzzleRepository(
    std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

std::vector<MistakeGameEntry>
ChessPuzzleRepository::getGamesWithMistakes(int64_t userId, int limit) {
  std::vector<MistakeGameEntry> rows;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return rows;
  }
  SqliteStatement stmt(handle,
                       "SELECT g.id, g.level, g.player_color, g.uci_moves, "
                       "GROUP_CONCAT(m.ply, ',') "
                       "FROM chess_games g "
                       "JOIN chess_move_logs m ON m.user_id = g.user_id "
                       "AND m.side = g.player_color "
                       "AND m.quality IN ('BLUNDER', 'MISTAKE', 'INACCURACY') "
                       "AND m.is_analysis = 0 "
                       "JOIN chess_sessions s ON s.id = m.session_id "
                       "AND s.uci_moves = g.uci_moves "
                       "WHERE g.user_id = ? AND g.moves_count >= 4 "
                       "AND g.id NOT IN (SELECT DISTINCT source_game_id FROM "
                       "chess_puzzles WHERE "
                       "user_id = ?) "
                       "GROUP BY g.id "
                       "ORDER BY g.id DESC LIMIT ?;");
  if (!stmt.isValid()) {
    return rows;
  }
  stmt.bind(1, userId);
  stmt.bind(2, userId);
  stmt.bind(3, static_cast<int64_t>(limit));
  while (stmt.step()) {
    MistakeGameEntry entry;
    entry.gameId = stmt.getInt64(0);
    entry.level = static_cast<int>(stmt.getInt64(1));
    entry.playerColor = stmt.getText(2);
    entry.uciMoves = stmt.getText(3);
    std::string pliesCsv = stmt.getText(4);
    std::istringstream pss(pliesCsv);
    std::string part;
    while (std::getline(pss, part, ',')) {
      if (!part.empty()) {
        int plyOneBased = std::stoi(part);
        if (plyOneBased >= 5) {
          entry.mistakePlies.push_back(plyOneBased - 1);
        }
      }
    }
    std::sort(entry.mistakePlies.begin(), entry.mistakePlies.end());
    entry.mistakePlies.erase(
        std::unique(entry.mistakePlies.begin(), entry.mistakePlies.end()),
        entry.mistakePlies.end());
    if (!entry.mistakePlies.empty()) {
      rows.push_back(std::move(entry));
    }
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

int ChessPuzzleRepository::getPuzzleRating(int64_t userId, int64_t puzzleId) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0 || puzzleId <= 0) {
    return 800;
  }
  SqliteStatement stmt(
      handle, "SELECT rating FROM chess_puzzles WHERE id = ? AND user_id = ?;");
  if (stmt.isValid()) {
    stmt.bind(1, puzzleId);
    stmt.bind(2, userId);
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

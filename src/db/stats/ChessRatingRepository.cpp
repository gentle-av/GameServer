#include "db/stats/ChessRatingRepository.h"
#include "db/core/SqliteStatement.h"
#include <algorithm>
#include <cmath>
#include <utility>

ChessRatingRepository::ChessRatingRepository(
    std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

UserChessRatings ChessRatingRepository::getRatings(int64_t userId) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return {};
  }
  ensureRowLocked(handle, userId);
  return readRatingsLocked(handle, userId);
}

nlohmann::json ChessRatingRepository::getRatingsJson(int64_t userId) {
  UserChessRatings r = getRatings(userId);
  return {{"bot_elo", r.botElo},
          {"pvp_elo", r.pvpElo},
          {"puzzle_elo", r.puzzleElo}};
}

RatingChangeResult ChessRatingRepository::updateBotRating(int64_t userId,
                                                          int opponentElo,
                                                          double actualScore) {
  RatingChangeResult res;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return res;
  }
  ensureRowLocked(handle, userId);
  UserChessRatings current = readRatingsLocked(handle, userId);
  int delta = computeEloDelta(current.botElo, opponentElo, actualScore, 24);
  int nextElo = std::clamp(current.botElo + delta, 100, 3200);
  res.delta = nextElo - current.botElo;
  res.newRating = nextElo;
  SqliteStatement stmt(
      handle, "UPDATE user_chess_ratings SET bot_elo = ?, updated_at = "
              "CURRENT_TIMESTAMP WHERE user_id = ?;");
  if (stmt.isValid()) {
    stmt.bind(1, static_cast<int64_t>(nextElo));
    stmt.bind(2, userId);
    stmt.stepResult();
  }
  res.allRatings = readRatingsLocked(handle, userId);
  return res;
}

RatingChangeResult ChessRatingRepository::updatePuzzleRating(int64_t userId,
                                                             int puzzleRating,
                                                             bool solved) {
  RatingChangeResult res;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return res;
  }
  ensureRowLocked(handle, userId);
  UserChessRatings current = readRatingsLocked(handle, userId);
  double actualScore = solved ? 1.0 : 0.0;
  int delta = computeEloDelta(current.puzzleElo, puzzleRating, actualScore, 24);
  if (solved && delta < 3) {
    delta = 3;
  } else if (!solved && delta > -3) {
    delta = -3;
  }
  int nextElo = std::clamp(current.puzzleElo + delta, 100, 3200);
  res.delta = nextElo - current.puzzleElo;
  res.newRating = nextElo;
  SqliteStatement stmt(
      handle, "UPDATE user_chess_ratings SET puzzle_elo = ?, updated_at = "
              "CURRENT_TIMESTAMP WHERE user_id = ?;");
  if (stmt.isValid()) {
    stmt.bind(1, static_cast<int64_t>(nextElo));
    stmt.bind(2, userId);
    stmt.stepResult();
  }
  res.allRatings = readRatingsLocked(handle, userId);
  return res;
}

void ChessRatingRepository::updatePvpRatings(int64_t whiteUserId,
                                             int64_t blackUserId,
                                             double whiteScore) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || whiteUserId <= 0 || blackUserId <= 0 ||
      whiteUserId == blackUserId) {
    return;
  }
  ensureRowLocked(handle, whiteUserId);
  ensureRowLocked(handle, blackUserId);
  UserChessRatings wRatings = readRatingsLocked(handle, whiteUserId);
  UserChessRatings bRatings = readRatingsLocked(handle, blackUserId);
  int wDelta =
      computeEloDelta(wRatings.pvpElo, bRatings.pvpElo, whiteScore, 32);
  int bDelta =
      computeEloDelta(bRatings.pvpElo, wRatings.pvpElo, 1.0 - whiteScore, 32);
  int nextWhite = std::clamp(wRatings.pvpElo + wDelta, 100, 3200);
  int nextBlack = std::clamp(bRatings.pvpElo + bDelta, 100, 3200);
  {
    SqliteStatement stmt(
        handle, "UPDATE user_chess_ratings SET pvp_elo = ?, updated_at = "
                "CURRENT_TIMESTAMP WHERE user_id = ?;");
    if (stmt.isValid()) {
      stmt.bind(1, static_cast<int64_t>(nextWhite));
      stmt.bind(2, whiteUserId);
      stmt.stepResult();
    }
  }
  {
    SqliteStatement stmt(
        handle, "UPDATE user_chess_ratings SET pvp_elo = ?, updated_at = "
                "CURRENT_TIMESTAMP WHERE user_id = ?;");
    if (stmt.isValid()) {
      stmt.bind(1, static_cast<int64_t>(nextBlack));
      stmt.bind(2, blackUserId);
      stmt.stepResult();
    }
  }
}

void ChessRatingRepository::ensureRowLocked(sqlite3 *handle, int64_t userId) {
  SqliteStatement stmt(
      handle, "INSERT OR IGNORE INTO user_chess_ratings (user_id) VALUES (?);");
  if (stmt.isValid()) {
    stmt.bind(1, userId);
    stmt.stepResult();
  }
}

UserChessRatings ChessRatingRepository::readRatingsLocked(sqlite3 *handle,
                                                          int64_t userId) {
  UserChessRatings ratings;
  SqliteStatement stmt(
      handle, "SELECT bot_elo, pvp_elo, puzzle_elo FROM user_chess_ratings "
              "WHERE user_id = ?;");
  if (stmt.isValid()) {
    stmt.bind(1, userId);
    if (stmt.step()) {
      ratings.botElo = static_cast<int>(stmt.getInt64(0));
      ratings.pvpElo = static_cast<int>(stmt.getInt64(1));
      ratings.puzzleElo = static_cast<int>(stmt.getInt64(2));
    }
  }
  return ratings;
}

int ChessRatingRepository::computeEloDelta(int playerElo, int opponentElo,
                                           double actualScore,
                                           int kFactor) const {
  double expected =
      1.0 / (1.0 + std::pow(10.0, (opponentElo - playerElo) / 400.0));
  return static_cast<int>(std::llround(kFactor * (actualScore - expected)));
}

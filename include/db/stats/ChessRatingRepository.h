#pragma once

#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>

struct UserChessRatings {
  int botElo = 800;
  int pvpElo = 800;
  int puzzleElo = 800;
};

struct RatingChangeResult {
  int newRating = 800;
  int delta = 0;
  UserChessRatings allRatings;
};

class ChessRatingRepository {
public:
  explicit ChessRatingRepository(std::shared_ptr<DatabaseConnection> db);
  UserChessRatings getRatings(int64_t userId);
  nlohmann::json getRatingsJson(int64_t userId);
  RatingChangeResult updateBotRating(int64_t userId, int opponentElo,
                                     double actualScore);
  RatingChangeResult updatePuzzleRating(int64_t userId, int puzzleRating,
                                        bool solved);
  void updatePvpRatings(int64_t whiteUserId, int64_t blackUserId,
                        double whiteScore);

private:
  void ensureRowLocked(sqlite3 *handle, int64_t userId);
  UserChessRatings readRatingsLocked(sqlite3 *handle, int64_t userId);
  int computeEloDelta(int playerElo, int opponentElo, double actualScore,
                      int kFactor) const;
  std::shared_ptr<DatabaseConnection> db;
};

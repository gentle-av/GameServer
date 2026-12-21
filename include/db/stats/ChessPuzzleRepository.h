#pragma once

#include "chess/ChessPuzzleGenerator.h"
#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

struct MistakeGameEntry {
  int64_t gameId = 0;
  int level = 1;
  std::string playerColor;
  std::string uciMoves;
  std::vector<int> mistakePlies;
};

class ChessPuzzleRepository {
public:
  explicit ChessPuzzleRepository(std::shared_ptr<DatabaseConnection> db);
  std::vector<MistakeGameEntry> getGamesWithMistakes(int64_t userId,
                                                     int limit = 5);
  int saveGeneratedPuzzles(int64_t userId,
                           const std::vector<GeneratedPuzzleCandidate> &items);
  nlohmann::json getNextPuzzle(int64_t userId, const std::string &phase,
                               int64_t excludeId = 0);
  int getPuzzleRating(int64_t userId, int64_t puzzleId);
  bool recordAttempt(int64_t userId, int64_t puzzleId, bool solved);
  nlohmann::json getSummary(int64_t userId);

private:
  std::shared_ptr<DatabaseConnection> db;
};

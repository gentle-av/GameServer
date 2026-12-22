#pragma once

#include "chess/ChessPuzzleGenerator.h"
#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

class ChessPuzzleRepository {
public:
  explicit ChessPuzzleRepository(std::shared_ptr<DatabaseConnection> db);
  int countByCategory(const std::string &category);
  int saveBankPuzzles(const std::vector<GeneratedPuzzleCandidate> &items);
  nlohmann::json getNextPuzzle(int64_t userId, const std::string &category,
                               int64_t excludeId = 0);
  int getPuzzleRating(int64_t puzzleId);
  bool recordAttempt(int64_t userId, int64_t puzzleId, bool solved);
  int getSolvedCount(int64_t userId);

private:
  std::shared_ptr<DatabaseConnection> db;
};

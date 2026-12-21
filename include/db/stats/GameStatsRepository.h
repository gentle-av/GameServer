#pragma once

#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

class GameStatsRepository {
public:
  explicit GameStatsRepository(std::shared_ptr<DatabaseConnection> db);
  bool recordScore(int64_t userId, const std::string &gameId, int64_t score,
                   int64_t level, int64_t lines);
  nlohmann::json getUserGameStats(int64_t userId, const std::string &gameId);
  nlohmann::json getAllUserStats(int64_t userId);
  nlohmann::json getUserHistory(int64_t userId, int limit = 25);
  nlohmann::json getLeaderboard(const std::string &gameId, int limit = 10);

private:
  std::shared_ptr<DatabaseConnection> db;
};

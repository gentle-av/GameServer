#pragma once

#include <cstdint>
#include <mutex>
#include <nlohmann/json.hpp>
#include <sqlite3.h>
#include <string>

class StatsDatabase {
public:
  explicit StatsDatabase(const std::string &dbPath);
  ~StatsDatabase();
  StatsDatabase(const StatsDatabase &) = delete;
  StatsDatabase &operator=(const StatsDatabase &) = delete;
  bool isOpen() const;
  bool recordScore(int64_t userId, const std::string &gameId, int64_t score,
                   int64_t level, int64_t lines);
  nlohmann::json getUserGameStats(int64_t userId, const std::string &gameId);
  nlohmann::json getAllUserStats(int64_t userId);
  nlohmann::json getUserHistory(int64_t userId, int limit = 25);
  nlohmann::json getLeaderboard(const std::string &gameId, int limit = 10);

private:
  bool initSchema();
  void seedGames();
  sqlite3 *db_ = nullptr;
  mutable std::mutex mutex_;
};

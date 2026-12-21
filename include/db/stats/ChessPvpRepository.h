#pragma once

#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

class ChessPvpRepository {
public:
  explicit ChessPvpRepository(std::shared_ptr<DatabaseConnection> db);
  int64_t createChallenge(int64_t fromUserId, int64_t toUserId,
                          const std::string &challengerColor,
                          std::string &errorOut);
  nlohmann::json respondChallenge(int64_t userId, int64_t challengeId,
                                  bool accept, std::string &errorOut);
  nlohmann::json getState(int64_t userId);
  nlohmann::json
  submitMove(int64_t userId, int64_t matchId, const std::string &uciMoves,
             const std::string &sanMoves, const std::string &nextTurn,
             const std::string &finishedResult, std::string &errorOut);
  nlohmann::json resignMatch(int64_t userId, int64_t matchId);

private:
  nlohmann::json fetchMatchLocked(sqlite3 *handle, int64_t matchId);
  void recordFinishedGamesLocked(sqlite3 *handle, int64_t whiteUserId,
                                 int64_t blackUserId,
                                 const std::string &winnerColor,
                                 const std::string &uciMoves,
                                 const std::string &sanMoves);
  std::shared_ptr<DatabaseConnection> db;
};

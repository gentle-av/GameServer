#pragma once

#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

class GoSessionRepository {
public:
  explicit GoSessionRepository(std::shared_ptr<DatabaseConnection> db);
  int64_t createSession(int64_t userId, int boardSize, int level, double komi,
                        const std::string &playerColor, bool twoPlayers);
  bool appendMove(int64_t sessionId, int64_t userId, int moveNumber,
                  const std::string &color, const std::string &vertex,
                  int capturedCount, int thinkMs, int blackCaptures,
                  int whiteCaptures);
  bool finishSession(int64_t sessionId, int64_t userId,
                     const std::string &status, const std::string &winner,
                     const std::string &scoreText, int blackCaptures,
                     int whiteCaptures);
  nlohmann::json getActiveSession(int64_t userId);
  nlohmann::json getHistoryList(int64_t userId, int limit = 30);
  nlohmann::json getSessionDetails(int64_t sessionId, int64_t userId);

private:
  nlohmann::json fetchSessionDetailsLocked(sqlite3 *handle, int64_t sessionId,
                                           int64_t userId);
  std::shared_ptr<DatabaseConnection> db;
};

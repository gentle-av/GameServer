#pragma once

#include <cstdint>
#include <mutex>
#include <nlohmann/json.hpp>
#include <sqlite3.h>
#include <string>

struct ChessMoveLogInput {
  int64_t sessionId = 0;
  int ply = 0;
  std::string side = "w";
  std::string uci;
  std::string san;
  int64_t thinkTimeMs = 0;
  bool isAnalysis = false;
  bool hintUsed = false;
  int evalCp = 0;
  int cpLoss = 0;
  int movePoints = 0;
  std::string quality;
  std::string uciMoves;
  std::string sanMoves;
  int movesCount = 0;
};

class StatsDatabase {
public:
  explicit StatsDatabase(const std::string &dbPath);
  ~StatsDatabase();
  StatsDatabase(const StatsDatabase &) = delete;
  StatsDatabase &operator=(const StatsDatabase &) = delete;
  bool isOpen() const;
  bool recordScore(int64_t userId, const std::string &gameId, int64_t score,
                   int64_t level, int64_t lines);
  int64_t startChessSession(int64_t userId, int level,
                            const std::string &playerColor);
  bool appendChessMove(int64_t userId, const ChessMoveLogInput &input);
  bool updateChessMoveEval(int64_t userId, int64_t sessionId, int ply,
                           int evalCp, int cpLoss, int movePoints,
                           const std::string &quality);
  bool finishChessSession(int64_t userId, int64_t sessionId,
                          const std::string &result, int64_t score,
                          int movesCount, const std::string &uciMoves,
                          const std::string &sanMoves);
  bool abandonChessSession(int64_t userId, int64_t sessionId);
  nlohmann::json getActiveChessSession(int64_t userId);
  nlohmann::json getUserChessStats(int64_t userId);
  nlohmann::json getUserChessGames(int64_t userId, int limit = 30);
  nlohmann::json getUserGameStats(int64_t userId, const std::string &gameId);
  nlohmann::json getAllUserStats(int64_t userId);
  nlohmann::json getUserHistory(int64_t userId, int limit = 25);
  nlohmann::json getLeaderboard(const std::string &gameId, int limit = 10);
  int64_t createPvpChallenge(int64_t fromUserId, int64_t toUserId,
                             const std::string &challengerColor,
                             std::string &errorOut);
  nlohmann::json respondPvpChallenge(int64_t userId, int64_t challengeId,
                                     bool accept, std::string &errorOut);
  nlohmann::json getPvpState(int64_t userId);
  nlohmann::json
  submitPvpMove(int64_t userId, int64_t matchId, const std::string &uciMoves,
                const std::string &sanMoves, const std::string &nextTurn,
                const std::string &finishedResult, std::string &errorOut);
  bool resignPvpMatch(int64_t userId, int64_t matchId);

private:
  bool initSchema();
  void migrateSchema();
  void seedGames();
  nlohmann::json fetchPvpMatchLocked(int64_t matchId);
  void recordPvpFinishedGamesLocked(int64_t whiteUserId, int64_t blackUserId,
                                    const std::string &winnerColor,
                                    const std::string &uciMoves,
                                    const std::string &sanMoves);
  sqlite3 *db_ = nullptr;
  mutable std::mutex mutex_;
};

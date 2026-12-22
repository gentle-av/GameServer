#pragma once

#include "db/core/DatabaseConnection.h"
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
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

struct ChessHintLogInput {
  int64_t sessionId = 0;
  int ply = 0;
  std::string side = "w";
  std::string advice;
  int maxHints = 3;
};

struct ChessHintLogResult {
  bool allowed = false;
  int hintsUsed = 0;
  int hintsRemaining = 0;
};

class ChessSessionRepository {
public:
  explicit ChessSessionRepository(std::shared_ptr<DatabaseConnection> db);
  int64_t startSession(int64_t userId, int level,
                       const std::string &playerColor);
  bool appendMove(int64_t userId, const ChessMoveLogInput &input);
  bool undoMoves(int64_t userId, int64_t sessionId, int targetPly,
                 const std::string &uciMoves, const std::string &sanMoves,
                 int movesCount);
  ChessHintLogResult logHintRequest(int64_t userId,
                                    const ChessHintLogInput &input);
  bool updateMoveEval(int64_t userId, int64_t sessionId, int ply, int evalCp,
                      int cpLoss, int movePoints, const std::string &quality);
  bool finishSession(int64_t userId, int64_t sessionId,
                     const std::string &result, int64_t score, int movesCount,
                     const std::string &uciMoves, const std::string &sanMoves);
  bool abandonSession(int64_t userId, int64_t sessionId);
  nlohmann::json getActiveSession(int64_t userId);
  nlohmann::json getUserChessStats(int64_t userId);
  nlohmann::json getUserChessGames(int64_t userId, int limit = 30);

private:
  std::shared_ptr<DatabaseConnection> db;
};

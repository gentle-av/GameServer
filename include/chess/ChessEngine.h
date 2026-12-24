#pragma once

#include "chess/ChessTypes.h"
#include <atomic>
#include <string>
#include <vector>

class ChessEngine {
public:
  ChessEngine() = default;
  ChessMoveResult computeBestMove(int level,
                                  const std::vector<std::string> &moves,
                                  const std::string &fen = "");
  ChessMoveEvalResult
  evaluatePlayerMove(int level, const std::vector<std::string> &movesBefore,
                     const std::string &playerMoveUci);
  ChessAnalysisResult analyzePosition(const std::vector<std::string> &moves,
                                      int multiPv = 3, int moveTimeMs = 320,
                                      const std::string &fen = "",
                                      bool isInteractive = true);
  std::string getFenAfterMoves(const std::vector<std::string> &moves);
  ChessLevelConfig getLevelConfig(int level) const;
  bool hasActivePlayerRequests() const;

private:
  UciSearchOutput querySingleMove(const ChessLevelConfig &cfg,
                                  const std::string &positionCmd) const;
  UciSearchOutput queryWeakMove(const ChessLevelConfig &cfg,
                                const std::string &positionCmd) const;
  std::vector<ChessAnalysisLine> queryMultiPv(const std::string &binaryPath,
                                              const std::string &positionCmd,
                                              int multiPv, int moveTimeMs,
                                              int skillLevel = 20) const;
  mutable std::atomic<int> activePlayerRequests{0};
};

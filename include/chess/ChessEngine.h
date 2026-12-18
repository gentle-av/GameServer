#pragma once

#include <mutex>
#include <string>
#include <vector>

struct ChessLevelConfig {
  int level;
  std::string title;
  int approxElo;
  std::string binaryPath;
  bool limitStrength;
  int skillLevel;
  int uciElo;
  int depth;
  int moveTimeMs;
};

struct ChessMoveResult {
  bool success = false;
  std::string bestMove;
  std::string ponderMove;
  std::string engineName;
  int approxElo = 600;
  std::string error;
};

class ChessEngine {
public:
  ChessEngine();
  ChessMoveResult computeBestMove(int level,
                                  const std::vector<std::string> &moves,
                                  const std::string &fen = "");
  ChessLevelConfig getLevelConfig(int level) const;

private:
  bool isValidUciMove(const std::string &move) const;
  bool isValidFen(const std::string &fen) const;
  std::string queryUciProcess(const ChessLevelConfig &cfg,
                              const std::string &positionCmd) const;
  mutable std::mutex mutex_;
};

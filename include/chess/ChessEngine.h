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
  int evalCp = 0;
  std::string error;
};

struct ChessMoveEvalResult {
  bool success = false;
  int evalBeforeCp = 0;
  int evalAfterCp = 0;
  int cpLoss = 0;
  int points = 0;
  std::string quality;
  std::string bestMove;
  std::string error;
};

class ChessEngine {
public:
  ChessEngine();
  ChessMoveResult computeBestMove(int level,
                                  const std::vector<std::string> &moves,
                                  const std::string &fen = "");
  ChessMoveEvalResult
  evaluatePlayerMove(int level, const std::vector<std::string> &movesBefore,
                     const std::string &playerMoveUci);
  ChessLevelConfig getLevelConfig(int level) const;

private:
  struct UciSearchOutput {
    std::string bestMove;
    std::string ponderMove;
    int scoreCp = 0;
  };
  bool isValidUciMove(const std::string &move) const;
  bool isValidFen(const std::string &fen) const;
  UciSearchOutput queryUciProcess(const ChessLevelConfig &cfg,
                                  const std::string &positionCmd) const;
  int parseScoreFromInfo(const std::string &line, int fallbackCp) const;
  mutable std::mutex mutex_;
};

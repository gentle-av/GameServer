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
  int blunderPercent;
};

struct ChessMoveResult {
  bool success = false;
  std::string bestMove;
  std::string ponderMove;
  std::string engineName;
  int approxElo = 200;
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

struct ChessAnalysisLine {
  int rank = 1;
  int scoreCp = 0;
  int mateIn = 0;
  std::string bestMove;
  std::vector<std::string> pv;
};

struct ChessAnalysisResult {
  bool success = false;
  std::vector<ChessAnalysisLine> lines;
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
  ChessAnalysisResult analyzePosition(const std::vector<std::string> &moves,
                                      int multiPv = 3, int moveTimeMs = 320);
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
  UciSearchOutput queryWeakMoveProcess(const ChessLevelConfig &cfg,
                                       const std::string &positionCmd) const;
  std::vector<ChessAnalysisLine>
  queryMultiPvProcess(const std::string &binaryPath,
                      const std::string &positionCmd, int multiPv,
                      int moveTimeMs, int skillLevel = 20) const;
  void parseMultiPvInfoLine(const std::string &line,
                            std::vector<ChessAnalysisLine> &lines) const;
  int parseScoreFromInfo(const std::string &line, int fallbackCp) const;
  mutable std::mutex mutex_;
};

#pragma once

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

struct UciSearchOutput {
  std::string bestMove;
  std::string ponderMove;
  int scoreCp = 0;
};

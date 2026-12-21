#pragma once

#include "chess/ChessTypes.h"
#include <string>
#include <vector>

class UciOutputParser {
public:
  static bool isValidUciMove(const std::string &move);
  static bool isValidFen(const std::string &fen);
  static int parseScoreFromInfo(const std::string &line, int fallbackCp);
  static void parseMultiPvInfoLine(const std::string &line,
                                   std::vector<ChessAnalysisLine> &lines);
  static void parseBestMoveLine(const std::string &bestMoveRaw,
                                UciSearchOutput &output);
};

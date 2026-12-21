#pragma once

#include "chess/ChessEngine.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct GeneratedPuzzleCandidate {
  int64_t sourceGameId = 0;
  int ply = 0;
  std::string phase;
  std::string playerColor;
  std::string initialUciMoves;
  std::string solutionUci;
  std::string themeHint;
  int evalCp = 0;
  int cpAdvantage = 0;
  int rating = 800;
};

class ChessPuzzleGenerator {
public:
  explicit ChessPuzzleGenerator(std::shared_ptr<ChessEngine> engine);
  std::vector<GeneratedPuzzleCandidate>
  extractFromMistakes(int64_t gameId, int level, const std::string &playerColor,
                      const std::string &uciMovesStr,
                      const std::vector<int> &mistakePlies,
                      int maxPuzzles = 4) const;

private:
  std::string detectGamePhase(const std::vector<std::string> &moves,
                              int ply) const;
  std::string buildThemeHint(const std::string &phase, int evalCp, int mateIn,
                             int playerMovesCount) const;
  std::string joinMoves(const std::vector<std::string> &moves,
                        size_t count) const;
  std::string joinSolution(const std::vector<std::string> &pv,
                           size_t targetPlies, int &outPlayerMoves) const;
  std::shared_ptr<ChessEngine> engine;
};

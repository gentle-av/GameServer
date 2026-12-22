#pragma once

#include "chess/ChessEngine.h"
#include <memory>
#include <string>
#include <vector>

struct GeneratedPuzzleCandidate {
  int64_t sourceGameId = 0;
  int ply = 0;
  std::string phase;
  std::string motif;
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
  generateBatch(const std::string &targetCategory, int count = 4) const;

private:
  std::vector<GeneratedPuzzleCandidate>
  mineFromLiveGame(const std::string &preferredCategory) const;
  std::string computePieceSignature(const std::string &fen) const;
  std::string buildThemeHint(const std::string &category,
                             int playerMovesCount) const;
  std::string joinSolution(const std::vector<std::string> &pv,
                           size_t targetPlies, int &outPlayerMoves) const;
  std::shared_ptr<ChessEngine> engine;
};

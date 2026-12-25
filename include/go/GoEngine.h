#pragma once

#include "go/GoTypes.h"
#include <string>
#include <vector>

class GoEngine {
public:
  GoEngine() = default;
  GoMoveResult computeBestMove(int boardSize, int level, double komi,
                               const std::string &botColor,
                               const std::vector<GoMoveInput> &moves) const;
  GoScoreResult estimateScore(int boardSize, double komi,
                              const std::vector<GoMoveInput> &moves) const;

private:
  std::string resolveBinary() const;
  bool isValidColor(const std::string &color) const;
  bool isValidVertex(const std::string &vertex, int boardSize) const;
  std::string buildSetupScript(int boardSize, double komi,
                               const std::vector<GoMoveInput> &moves) const;
};

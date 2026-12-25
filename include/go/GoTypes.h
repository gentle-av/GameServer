#pragma once

#include <string>

struct GoMoveInput {
  std::string color;
  std::string vertex;
};

struct GoMoveResult {
  bool success = false;
  std::string move;
  std::string error;
};

struct GoScoreResult {
  bool success = false;
  std::string scoreText;
  std::string winner;
  double margin = 0.0;
  std::string error;
};

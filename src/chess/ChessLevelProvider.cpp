#include "chess/ChessLevelProvider.h"
#include <algorithm>
#include <unistd.h>

ChessLevelConfig ChessLevelProvider::getConfig(int level) {
  int clamped = std::clamp(level, 1, 24);
  const std::string fairyBin = "/usr/bin/fairy-stockfish";
  const std::string sfBin = "/usr/bin/stockfish";
  switch (clamped) {
  case 1:
    return {1, "Уровень 1", 200, fairyBin, false, 0, 200, 1, 50, 68};
  case 2:
    return {2, "Уровень 2", 250, fairyBin, false, 0, 250, 1, 55, 62};
  case 3:
    return {3, "Уровень 3", 300, fairyBin, false, 0, 300, 1, 60, 56};
  case 4:
    return {4, "Уровень 4", 350, fairyBin, false, 1, 350, 1, 65, 50};
  case 5:
    return {5, "Уровень 5", 400, fairyBin, false, 1, 400, 1, 70, 44};
  case 6:
    return {6, "Уровень 6", 450, fairyBin, false, 2, 450, 1, 75, 38};
  case 7:
    return {7, "Уровень 7", 500, fairyBin, false, 2, 500, 2, 80, 32};
  case 8:
    return {8, "Уровень 8", 550, fairyBin, false, 3, 550, 2, 85, 27};
  case 9:
    return {9, "Уровень 9", 600, fairyBin, false, 3, 600, 2, 95, 22};
  case 10:
    return {10, "Уровень 10", 650, fairyBin, false, 4, 650, 2, 105, 18};
  case 11:
    return {11, "Уровень 11", 700, fairyBin, false, 5, 700, 2, 115, 14};
  case 12:
    return {12, "Уровень 12", 750, fairyBin, false, 6, 750, 3, 125, 10};
  case 13:
    return {13, "Уровень 13", 800, fairyBin, false, 7, 800, 3, 135, 7};
  case 14:
    return {14, "Уровень 14", 850, fairyBin, false, 8, 850, 3, 145, 4};
  case 15:
    return {15, "Уровень 15", 900, fairyBin, false, 9, 900, 3, 160, 2};
  case 16:
    return {16, "Уровень 16", 950, sfBin, true, 20, 1320, 0, 175, 12};
  case 17:
    return {17, "Уровень 17", 1000, sfBin, true, 20, 1320, 0, 185, 8};
  case 18:
    return {18, "Уровень 18", 1050, sfBin, true, 20, 1320, 0, 195, 5};
  case 19:
    return {19, "Уровень 19", 1100, sfBin, true, 20, 1320, 0, 205, 2};
  case 20:
    return {20, "Уровень 20", 1150, sfBin, true, 20, 1320, 0, 215, 0};
  case 21:
    return {21, "Уровень 21", 1200, sfBin, true, 20, 1340, 0, 225, 0};
  case 22:
    return {22, "Уровень 22", 1250, sfBin, true, 20, 1360, 0, 235, 0};
  case 23:
    return {23, "Уровень 23", 1300, sfBin, true, 20, 1380, 0, 245, 0};
  default:
    return {24, "Уровень 24", 1350, sfBin, true, 20, 1400, 0, 260, 0};
  }
}

std::string ChessLevelProvider::resolveBestAvailableBinary() {
  if (access("/usr/bin/stockfish", X_OK) == 0) {
    return "/usr/bin/stockfish";
  }
  return "/usr/bin/fairy-stockfish";
}

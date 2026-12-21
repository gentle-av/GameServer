#pragma once

#include "chess/ChessTypes.h"
#include <string>

class ChessLevelProvider {
public:
  static ChessLevelConfig getConfig(int level);
  static std::string resolveBestAvailableBinary();
};

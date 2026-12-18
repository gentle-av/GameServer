#pragma once

#include "chess/ChessEngine.h"
#include <html-server/app/App.h>
#include <memory>

class ChessController {
public:
  explicit ChessController(std::shared_ptr<ChessEngine> engine);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleLevels(const StringHttpRequest &req);
  std::shared_ptr<ChessEngine> engine_;
};

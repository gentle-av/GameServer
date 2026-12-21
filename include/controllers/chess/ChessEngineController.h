#pragma once

#include "chess/ChessEngine.h"
#include "db/stats/ChessSessionRepository.h"
#include <html-server/app/App.h>
#include <memory>

class ChessEngineController {
public:
  ChessEngineController(std::shared_ptr<ChessEngine> engine,
                        std::shared_ptr<ChessSessionRepository> sessionRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleEvaluateMove(const StringHttpRequest &req);
  StringHttpResponse handleAnalyze(const StringHttpRequest &req);
  StringHttpResponse handleLevels(const StringHttpRequest &req);
  std::shared_ptr<ChessEngine> engine;
  std::shared_ptr<ChessSessionRepository> sessionRepo;
};

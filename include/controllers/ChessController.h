#pragma once

#include "chess/ChessEngine.h"
#include "db/StatsDatabase.h"
#include <html-server/app/App.h>
#include <memory>

class ChessController {
public:
  ChessController(std::shared_ptr<ChessEngine> engine,
                  std::shared_ptr<StatsDatabase> statsDb);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleEvaluateMove(const StringHttpRequest &req);
  StringHttpResponse handleAnalyze(const StringHttpRequest &req);
  StringHttpResponse handleLevels(const StringHttpRequest &req);
  StringHttpResponse handleStartSession(const StringHttpRequest &req);
  StringHttpResponse handleRecordMove(const StringHttpRequest &req);
  StringHttpResponse handleActiveSession(const StringHttpRequest &req);
  StringHttpResponse handleAbandonSession(const StringHttpRequest &req);
  StringHttpResponse handleSaveGame(const StringHttpRequest &req);
  StringHttpResponse handleListGames(const StringHttpRequest &req);
  StringHttpResponse handleChessStats(const StringHttpRequest &req);
  StringHttpResponse handlePvpChallenge(const StringHttpRequest &req);
  StringHttpResponse handlePvpState(const StringHttpRequest &req);
  StringHttpResponse handlePvpRespond(const StringHttpRequest &req);
  StringHttpResponse handlePvpMove(const StringHttpRequest &req);
  StringHttpResponse handlePvpResign(const StringHttpRequest &req);
  std::shared_ptr<ChessEngine> engine_;
  std::shared_ptr<StatsDatabase> statsDb_;
};

#pragma once

#include "db/stats/ChessSessionRepository.h"
#include <html-server/app/App.h>
#include <memory>

class ChessSessionController {
public:
  explicit ChessSessionController(
      std::shared_ptr<ChessSessionRepository> sessionRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleStartSession(const StringHttpRequest &req);
  StringHttpResponse handleRecordMove(const StringHttpRequest &req);
  StringHttpResponse handleActiveSession(const StringHttpRequest &req);
  StringHttpResponse handleAbandonSession(const StringHttpRequest &req);
  StringHttpResponse handleSaveGame(const StringHttpRequest &req);
  StringHttpResponse handleListGames(const StringHttpRequest &req);
  StringHttpResponse handleChessStats(const StringHttpRequest &req);
  std::shared_ptr<ChessSessionRepository> sessionRepo;
};

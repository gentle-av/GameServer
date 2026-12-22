#pragma once

#include "db/stats/ChessRatingRepository.h"
#include "db/stats/ChessSessionRepository.h"
#include <html-server/app/App.h>
#include <memory>

class ChessSessionController {
public:
  ChessSessionController(std::shared_ptr<ChessSessionRepository> chessRepo,
                         std::shared_ptr<ChessRatingRepository> ratingRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleSessionStart(const StringHttpRequest &req);
  StringHttpResponse handleSessionMove(const StringHttpRequest &req);
  StringHttpResponse handleSessionUndo(const StringHttpRequest &req);
  StringHttpResponse handleSessionHint(const StringHttpRequest &req);
  StringHttpResponse handleGetActive(const StringHttpRequest &req);
  StringHttpResponse handleSessionAbandon(const StringHttpRequest &req);
  StringHttpResponse handleSaveGame(const StringHttpRequest &req);
  StringHttpResponse handleGetGames(const StringHttpRequest &req);
  StringHttpResponse handleGetRatings(const StringHttpRequest &req);
  std::shared_ptr<ChessSessionRepository> chessRepo;
  std::shared_ptr<ChessRatingRepository> ratingRepo;
};

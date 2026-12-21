#pragma once

#include "db/stats/ChessPvpRepository.h"
#include "db/stats/ChessRatingRepository.h"
#include <html-server/app/App.h>
#include <memory>

class ChessPvpController {
public:
  ChessPvpController(std::shared_ptr<ChessPvpRepository> pvpRepo,
                     std::shared_ptr<ChessRatingRepository> ratingRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleGetState(const StringHttpRequest &req);
  StringHttpResponse handleChallenge(const StringHttpRequest &req);
  StringHttpResponse handleRespond(const StringHttpRequest &req);
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleResign(const StringHttpRequest &req);
  std::shared_ptr<ChessPvpRepository> pvpRepo;
  std::shared_ptr<ChessRatingRepository> ratingRepo;
};

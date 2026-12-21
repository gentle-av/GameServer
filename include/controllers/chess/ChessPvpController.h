#pragma once

#include "db/stats/ChessPvpRepository.h"
#include <html-server/app/App.h>
#include <memory>

class ChessPvpController {
public:
  explicit ChessPvpController(std::shared_ptr<ChessPvpRepository> pvpRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleChallenge(const StringHttpRequest &req);
  StringHttpResponse handleState(const StringHttpRequest &req);
  StringHttpResponse handleRespond(const StringHttpRequest &req);
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleResign(const StringHttpRequest &req);
  std::shared_ptr<ChessPvpRepository> pvpRepo;
};

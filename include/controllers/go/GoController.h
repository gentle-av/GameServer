#pragma once

#include "db/stats/GoSessionRepository.h"
#include "go/GoEngine.h"
#include <cstdint>
#include <html-server/app/App.h>
#include <memory>

class GoController {
public:
  GoController(std::shared_ptr<GoEngine> engine,
               std::shared_ptr<GoSessionRepository> sessionRepo);
  void registerRoutes(App &app);

private:
  int64_t resolveUserId(const StringHttpRequest &req) const;
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleScore(const StringHttpRequest &req);
  StringHttpResponse handleStartSession(const StringHttpRequest &req);
  StringHttpResponse handleLogMove(const StringHttpRequest &req);
  StringHttpResponse handleFinishSession(const StringHttpRequest &req);
  StringHttpResponse handleGetActiveSession(const StringHttpRequest &req);
  StringHttpResponse handleGetHistory(const StringHttpRequest &req);
  StringHttpResponse handleGetSessionDetail(const StringHttpRequest &req);
  std::shared_ptr<GoEngine> engine;
  std::shared_ptr<GoSessionRepository> sessionRepo;
};

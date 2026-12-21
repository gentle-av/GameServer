#pragma once

#include "db/stats/GameStatsRepository.h"
#include <html-server/app/App.h>
#include <memory>

class StatsController {
public:
  explicit StatsController(std::shared_ptr<GameStatsRepository> statsRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleRecordScore(const StringHttpRequest &req);
  StringHttpResponse handleGetAllStats(const StringHttpRequest &req);
  StringHttpResponse handleGetGameStats(const StringHttpRequest &req);
  std::shared_ptr<GameStatsRepository> statsRepo;
};

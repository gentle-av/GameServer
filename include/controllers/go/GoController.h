#pragma once

#include "go/GoEngine.h"
#include <html-server/app/App.h>
#include <memory>

class GoController {
public:
  explicit GoController(std::shared_ptr<GoEngine> engine);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleMove(const StringHttpRequest &req);
  StringHttpResponse handleScore(const StringHttpRequest &req);
  std::shared_ptr<GoEngine> engine;
};

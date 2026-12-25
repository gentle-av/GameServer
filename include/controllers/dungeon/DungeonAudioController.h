#pragma once

#include <html-server/app/App.h>
#include <string>

class DungeonAudioController {
public:
  explicit DungeonAudioController(std::string levelsDir);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleGetTracks(const StringHttpRequest &req);
  std::string levelsDir;
};

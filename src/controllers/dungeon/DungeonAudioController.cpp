#include "controllers/dungeon/DungeonAudioController.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

DungeonAudioController::DungeonAudioController(std::string levelsDir)
    : levelsDir(std::move(levelsDir)) {}

void DungeonAudioController::registerRoutes(App &app) {
  app.get("/api/dungeon/tracks", [this](const StringHttpRequest &req) {
    return handleGetTracks(req);
  });
}

StringHttpResponse
DungeonAudioController::handleGetTracks(const StringHttpRequest &req) {
  (void)req;
  StringHttpResponse resp;
  std::vector<std::string> tracks;
  std::error_code ec;
  std::filesystem::path dirPath(levelsDir);
  if (std::filesystem::exists(dirPath, ec) &&
      std::filesystem::is_directory(dirPath, ec)) {
    for (const auto &entry : std::filesystem::directory_iterator(dirPath, ec)) {
      if (!entry.is_regular_file(ec)) {
        continue;
      }
      std::string ext = entry.path().extension().string();
      std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
      });
      if (ext == ".flac" || ext == ".mp3" || ext == ".ogg" || ext == ".wav") {
        tracks.push_back(entry.path().filename().string());
      }
    }
  }
  std::sort(tracks.begin(), tracks.end());
  nlohmann::json payload = {{"success", true}, {"data", {{"tracks", tracks}}}};
  resp.setStatus(200);
  resp.setJsonContent(payload.dump());
  return resp;
}

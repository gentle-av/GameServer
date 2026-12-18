#include "controllers/StatsController.h"
#include <nlohmann/json.hpp>

StatsController::StatsController(std::shared_ptr<StatsDatabase> statsDb)
    : statsDb_(std::move(statsDb)) {}

void StatsController::registerRoutes(App &app) {
  app.post("/api/stats", [this](const StringHttpRequest &req) {
    return handleRecordScore(req);
  });
  app.get("/api/stats", [this](const StringHttpRequest &req) {
    return handleGetAllStats(req);
  });
  app.get("/api/stats/:game", [this](const StringHttpRequest &req) {
    return handleGetGameStats(req);
  });
}

StringHttpResponse
StatsController::handleRecordScore(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    std::string gameId = body.value("game_id", std::string());
    int64_t score = body.value("score", int64_t{0});
    int64_t level = body.value("level", int64_t{1});
    int64_t lines = body.value("lines", int64_t{0});
    if (!statsDb_->recordScore(userId, gameId, score, level, lines)) {
      resp.setStatus(400);
      resp.setJsonContent(
          R"({"success":false,"error":"Invalid stats payload"})");
      return resp;
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"user", statsDb_->getUserGameStats(userId, gameId)},
          {"leaderboard", statsDb_->getLeaderboard(gameId, 10)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON"})");
    return resp;
  }
}

StringHttpResponse
StatsController::handleGetAllStats(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json leaderboards = nlohmann::json::object();
    for (const auto &gameId :
         {"snake", "tetris", "dungeon", "arrows", "chess"}) {
      leaderboards[gameId] = statsDb_->getLeaderboard(gameId, 10);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"games", statsDb_->getAllUserStats(userId)},
          {"leaderboards", leaderboards},
          {"history", statsDb_->getUserHistory(userId, 25)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Failed to load stats"})");
    return resp;
  }
}

StringHttpResponse
StatsController::handleGetGameStats(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    std::string gameId = req.getParam("game", "");
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"user", statsDb_->getUserGameStats(userId, gameId)},
          {"leaderboard", statsDb_->getLeaderboard(gameId, 10)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Failed to load stats"})");
    return resp;
  }
}

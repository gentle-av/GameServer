#include "controllers/stats/StatsController.h"
#include <nlohmann/json.hpp>
#include <utility>

StatsController::StatsController(std::shared_ptr<GameStatsRepository> statsRepo)
    : statsRepo(std::move(statsRepo)) {}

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
    if (!statsRepo->recordScore(userId, gameId, score, level, lines)) {
      resp.setStatus(400);
      resp.setJsonContent(
          R"({"success":false,"error":"Invalid stats payload"})");
      return resp;
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"user", statsRepo->getUserGameStats(userId, gameId)},
          {"leaderboard", statsRepo->getLeaderboard(gameId, 10)}}}};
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
      leaderboards[gameId] = statsRepo->getLeaderboard(gameId, 10);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"games", statsRepo->getAllUserStats(userId)},
          {"leaderboards", leaderboards},
          {"history", statsRepo->getUserHistory(userId, 25)}}}};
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
         {{"user", statsRepo->getUserGameStats(userId, gameId)},
          {"leaderboard", statsRepo->getLeaderboard(gameId, 10)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Failed to load stats"})");
    return resp;
  }
}

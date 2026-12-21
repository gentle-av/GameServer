#include "controllers/chess/ChessPvpController.h"
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <utility>

ChessPvpController::ChessPvpController(
    std::shared_ptr<ChessPvpRepository> pvpRepo)
    : pvpRepo(std::move(pvpRepo)) {}

void ChessPvpController::registerRoutes(App &app) {
  app.post("/api/chess/pvp/challenge", [this](const StringHttpRequest &req) {
    return handleChallenge(req);
  });
  app.get("/api/chess/pvp/state",
          [this](const StringHttpRequest &req) { return handleState(req); });
  app.post("/api/chess/pvp/respond",
           [this](const StringHttpRequest &req) { return handleRespond(req); });
  app.post("/api/chess/pvp/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.post("/api/chess/pvp/resign",
           [this](const StringHttpRequest &req) { return handleResign(req); });
}

StringHttpResponse
ChessPvpController::handleChallenge(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t targetUserId = body.value("target_user_id", int64_t{0});
    std::string color = body.value("color", std::string("w"));
    std::string err;
    int64_t challengeId =
        pvpRepo->createChallenge(userId, targetUserId, color, err);
    if (challengeId <= 0) {
      resp.setStatus(400);
      nlohmann::json payload = {{"success", false}, {"error", err}};
      resp.setJsonContent(payload.dump());
      return resp;
    }
    nlohmann::json payload = {{"success", true},
                              {"data", {{"challenge_id", challengeId}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON payload"})");
    return resp;
  }
}

StringHttpResponse
ChessPvpController::handleState(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {{"success", true},
                              {"data", pvpRepo->getState(userId)}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to load PvP state"})");
    return resp;
  }
}

StringHttpResponse
ChessPvpController::handleRespond(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t challengeId = body.value("challenge_id", int64_t{0});
    std::string action = body.value("action", std::string("decline"));
    bool accept = action == "accept";
    std::string err;
    nlohmann::json matchObj =
        pvpRepo->respondChallenge(userId, challengeId, accept, err);
    if (!err.empty()) {
      resp.setStatus(400);
      nlohmann::json payload = {{"success", false}, {"error", err}};
      resp.setJsonContent(payload.dump());
      return resp;
    }
    nlohmann::json payload = {{"success", true},
                              {"data", {{"match", matchObj}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON payload"})");
    return resp;
  }
}

StringHttpResponse
ChessPvpController::handleMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t matchId = body.value("match_id", int64_t{0});
    std::string uciMoves = body.value("uci_moves", std::string());
    std::string sanMoves = body.value("san_moves", std::string());
    std::string finishedResult = body.value("result", std::string());
    std::istringstream iss(uciMoves);
    std::string tok;
    int plies = 0;
    while (iss >> tok) {
      plies += 1;
    }
    std::string nextTurn = (plies % 2 == 1) ? "b" : "w";
    std::string err;
    nlohmann::json matchObj = pvpRepo->submitMove(
        userId, matchId, uciMoves, sanMoves, nextTurn, finishedResult, err);
    if (!err.empty() || matchObj.is_null()) {
      resp.setStatus(400);
      nlohmann::json payload = {{"success", false},
                                {"error", err.empty() ? "Ошибка хода" : err}};
      resp.setJsonContent(payload.dump());
      return resp;
    }
    nlohmann::json payload = {{"success", true},
                              {"data", {{"match", matchObj}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON payload"})");
    return resp;
  }
}

StringHttpResponse
ChessPvpController::handleResign(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t matchId = body.value("match_id", int64_t{0});
    if (!pvpRepo->resignMatch(userId, matchId)) {
      resp.setStatus(400);
      resp.setJsonContent(
          R"({"success":false,"error":"Не удалось сдаться в партии"})");
      return resp;
    }
    nlohmann::json payload = {{"success", true}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON payload"})");
    return resp;
  }
}

#include "controllers/chess/ChessPvpController.h"
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

ChessPvpController::ChessPvpController(
    std::shared_ptr<ChessPvpRepository> pvpRepo,
    std::shared_ptr<ChessRatingRepository> ratingRepo)
    : pvpRepo(std::move(pvpRepo)), ratingRepo(std::move(ratingRepo)) {}

void ChessPvpController::registerRoutes(App &app) {
  app.get("/api/chess/pvp/state",
          [this](const StringHttpRequest &req) { return handleGetState(req); });
  app.post("/api/chess/pvp/challenge", [this](const StringHttpRequest &req) {
    return handleChallenge(req);
  });
  app.post("/api/chess/pvp/respond",
           [this](const StringHttpRequest &req) { return handleRespond(req); });
  app.post("/api/chess/pvp/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.post("/api/chess/pvp/resign",
           [this](const StringHttpRequest &req) { return handleResign(req); });
}

StringHttpResponse
ChessPvpController::handleGetState(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json state = pvpRepo->getState(userId);
    state["ratings"] = ratingRepo->getRatingsJson(userId);
    nlohmann::json payload = {{"success", true}, {"data", state}};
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
ChessPvpController::handleChallenge(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t targetUserId = body.value("target_user_id", int64_t{0});
    std::string color = body.value("color", std::string("w"));
    std::string errorOut;
    int64_t challengeId =
        pvpRepo->createChallenge(userId, targetUserId, color, errorOut);
    if (challengeId <= 0) {
      resp.setStatus(409);
      nlohmann::json err = {{"success", false},
                            {"error", errorOut.empty()
                                          ? "Не удалось отправить вызов"
                                          : errorOut}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    nlohmann::json payload = {{"success", true},
                              {"data", {{"challenge_id", challengeId}}}};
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
ChessPvpController::handleRespond(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t challengeId = body.value("challenge_id", int64_t{0});
    std::string action = body.value("action", std::string("decline"));
    bool accept = (action == "accept");
    std::string errorOut;
    nlohmann::json match =
        pvpRepo->respondChallenge(userId, challengeId, accept, errorOut);
    if (!errorOut.empty()) {
      resp.setStatus(400);
      nlohmann::json err = {{"success", false}, {"error", errorOut}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    nlohmann::json payload = {{"success", true}, {"data", {{"match", match}}}};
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
ChessPvpController::handleMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t matchId = body.value("match_id", int64_t{0});
    std::string uciMoves = body.value("uci_moves", std::string(""));
    std::string sanMoves = body.value("san_moves", std::string(""));
    std::string nextTurn = body.value("next_turn", std::string("b"));
    std::string result = body.value("result", std::string(""));
    std::string errorOut;
    nlohmann::json match = pvpRepo->submitMove(
        userId, matchId, uciMoves, sanMoves, nextTurn, result, errorOut);
    if (match.is_null()) {
      resp.setStatus(409);
      nlohmann::json err = {
          {"success", false},
          {"error", errorOut.empty() ? "Сейчас не ваш ход" : errorOut}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    if (match.value("status", std::string("")) == "FINISHED") {
      int64_t whiteId = match.value("white_user_id", int64_t{0});
      int64_t blackId = match.value("black_user_id", int64_t{0});
      std::string winnerColor = match.value("winner_color", std::string(""));
      double whiteScore =
          winnerColor == "w" ? 1.0 : (winnerColor == "b" ? 0.0 : 0.5);
      ratingRepo->updatePvpRatings(whiteId, blackId, whiteScore);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"match", match}, {"ratings", ratingRepo->getRatingsJson(userId)}}}};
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
ChessPvpController::handleResign(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t matchId = body.value("match_id", int64_t{0});
    nlohmann::json match = pvpRepo->resignMatch(userId, matchId);
    if (!match.is_null() &&
        match.value("status", std::string("")) == "FINISHED") {
      int64_t whiteId = match.value("white_user_id", int64_t{0});
      int64_t blackId = match.value("black_user_id", int64_t{0});
      std::string winnerColor = match.value("winner_color", std::string(""));
      double whiteScore =
          winnerColor == "w" ? 1.0 : (winnerColor == "b" ? 0.0 : 0.5);
      ratingRepo->updatePvpRatings(whiteId, blackId, whiteScore);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"match", match}, {"ratings", ratingRepo->getRatingsJson(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON"})");
    return resp;
  }
}

#include "controllers/chess/ChessSessionController.h"
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

ChessSessionController::ChessSessionController(
    std::shared_ptr<ChessSessionRepository> sessionRepo)
    : sessionRepo(std::move(sessionRepo)) {}

void ChessSessionController::registerRoutes(App &app) {
  app.post("/api/chess/session/start", [this](const StringHttpRequest &req) {
    return handleStartSession(req);
  });
  app.post("/api/chess/session/move", [this](const StringHttpRequest &req) {
    return handleRecordMove(req);
  });
  app.get("/api/chess/active", [this](const StringHttpRequest &req) {
    return handleActiveSession(req);
  });
  app.post("/api/chess/session/abandon", [this](const StringHttpRequest &req) {
    return handleAbandonSession(req);
  });
  app.post("/api/chess/games", [this](const StringHttpRequest &req) {
    return handleSaveGame(req);
  });
  app.get("/api/chess/games", [this](const StringHttpRequest &req) {
    return handleListGames(req);
  });
  app.get("/api/chess/stats", [this](const StringHttpRequest &req) {
    return handleChessStats(req);
  });
}

StringHttpResponse
ChessSessionController::handleStartSession(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int level = body.value("level", 1);
    std::string playerColor = body.value("player_color", std::string("w"));
    int64_t sessionId = sessionRepo->startSession(userId, level, playerColor);
    if (sessionId <= 0) {
      resp.setStatus(400);
      resp.setJsonContent(
          R"({"success":false,"error":"Failed to start session"})");
      return resp;
    }
    nlohmann::json payload = {{"success", true},
                              {"data", {{"session_id", sessionId}}}};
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
ChessSessionController::handleRecordMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    ChessMoveLogInput input;
    input.sessionId = body.value("session_id", int64_t{0});
    input.ply = body.value("ply", 0);
    input.side = body.value("side", std::string("w"));
    input.uci = body.value("uci", std::string());
    input.san = body.value("san", std::string());
    input.thinkTimeMs = body.value("think_time_ms", int64_t{0});
    input.isAnalysis = body.value("is_analysis", false);
    input.hintUsed = body.value("hint_used", false);
    input.evalCp = body.value("eval_cp", 0);
    input.cpLoss = body.value("cp_loss", 0);
    input.movePoints = body.value("move_points", 0);
    input.quality = body.value("quality", std::string());
    input.uciMoves = body.value("uci_moves", std::string());
    input.sanMoves = body.value("san_moves", std::string());
    input.movesCount = body.value("moves_count", 0);
    if (!sessionRepo->appendMove(userId, input)) {
      resp.setStatus(400);
      resp.setJsonContent(
          R"({"success":false,"error":"Failed to log chess move"})");
      return resp;
    }
    nlohmann::json payload = {{"success", true}};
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
ChessSessionController::handleActiveSession(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data", {{"session", sessionRepo->getActiveSession(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to check active session"})");
    return resp;
  }
}

StringHttpResponse
ChessSessionController::handleAbandonSession(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    int64_t sessionId = 0;
    if (!req.getBodyString().empty()) {
      auto body = nlohmann::json::parse(req.getBodyString());
      sessionId = body.value("session_id", int64_t{0});
    }
    sessionRepo->abandonSession(userId, sessionId);
    nlohmann::json payload = {{"success", true}};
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
ChessSessionController::handleSaveGame(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t sessionId = body.value("session_id", int64_t{0});
    std::string result = body.value("result", std::string());
    int64_t score = body.value("score", int64_t{0});
    int movesCount = body.value("moves_count", 0);
    std::string uciMoves = body.value("uci_moves", std::string());
    std::string sanMoves = body.value("san_moves", std::string());
    if (!sessionRepo->finishSession(userId, sessionId, result, score,
                                    movesCount, uciMoves, sanMoves)) {
      resp.setStatus(400);
      resp.setJsonContent(
          R"({"success":false,"error":"Invalid chess game payload"})");
      return resp;
    }
    nlohmann::json payload = {{"success", true}};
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
ChessSessionController::handleListGames(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"games", sessionRepo->getUserChessGames(userId, 30)},
          {"stats", sessionRepo->getUserChessStats(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to load chess games"})");
    return resp;
  }
}

StringHttpResponse
ChessSessionController::handleChessStats(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data", {{"stats", sessionRepo->getUserChessStats(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to load chess stats"})");
    return resp;
  }
}

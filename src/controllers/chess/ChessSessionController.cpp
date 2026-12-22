#include "controllers/chess/ChessSessionController.h"
#include "chess/ChessLevelProvider.h"
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

ChessSessionController::ChessSessionController(
    std::shared_ptr<ChessSessionRepository> chessRepo,
    std::shared_ptr<ChessRatingRepository> ratingRepo)
    : chessRepo(std::move(chessRepo)), ratingRepo(std::move(ratingRepo)) {}

void ChessSessionController::registerRoutes(App &app) {
  app.post("/api/chess/session/start", [this](const StringHttpRequest &req) {
    return handleSessionStart(req);
  });
  app.post("/api/chess/session/move", [this](const StringHttpRequest &req) {
    return handleSessionMove(req);
  });
  app.post("/api/chess/session/undo", [this](const StringHttpRequest &req) {
    return handleSessionUndo(req);
  });
  app.post("/api/chess/session/hint", [this](const StringHttpRequest &req) {
    return handleSessionHint(req);
  });
  app.get("/api/chess/active", [this](const StringHttpRequest &req) {
    return handleGetActive(req);
  });
  app.post("/api/chess/session/abandon", [this](const StringHttpRequest &req) {
    return handleSessionAbandon(req);
  });
  app.post("/api/chess/games", [this](const StringHttpRequest &req) {
    return handleSaveGame(req);
  });
  app.get("/api/chess/games",
          [this](const StringHttpRequest &req) { return handleGetGames(req); });
  app.get("/api/chess/ratings", [this](const StringHttpRequest &req) {
    return handleGetRatings(req);
  });
}

StringHttpResponse
ChessSessionController::handleSessionUndo(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t sessionId = body.value("session_id", int64_t{0});
    int targetPly = body.value("target_ply", 0);
    std::string uciMoves = body.value("uci_moves", std::string(""));
    std::string sanMoves = body.value("san_moves", std::string(""));
    int movesCount = body.value("moves_count", 0);
    chessRepo->undoMoves(userId, sessionId, targetPly, uciMoves, sanMoves,
                         movesCount);
    nlohmann::json payload = {{"success", true},
                              {"data", nlohmann::json::object()}};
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
ChessSessionController::handleSessionHint(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    ChessHintLogInput input;
    input.sessionId = body.value("session_id", int64_t{0});
    input.ply = body.value("ply", 0);
    input.side = body.value("side", std::string("w"));
    input.advice = body.value("advice", std::string(""));
    input.maxHints = body.value("max_hints", 3);
    ChessHintLogResult logRes = chessRepo->logHintRequest(userId, input);
    nlohmann::json payload = {{"success", true},
                              {"data",
                               {{"allowed", logRes.allowed},
                                {"hints_used", logRes.hintsUsed},
                                {"hints_remaining", logRes.hintsRemaining}}}};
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
ChessSessionController::handleSessionStart(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int level = body.value("level", 1);
    std::string playerColor = body.value("player_color", std::string("w"));
    int64_t sessionId = chessRepo->startSession(userId, level, playerColor);
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"session_id", sessionId},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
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
ChessSessionController::handleSessionMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    ChessMoveLogInput input;
    input.sessionId = body.value("session_id", int64_t{0});
    input.ply = body.value("ply", 0);
    input.side = body.value("side", std::string("w"));
    input.uci = body.value("uci", std::string(""));
    input.san = body.value("san", std::string(""));
    input.thinkTimeMs = body.value("think_time_ms", int64_t{0});
    input.isAnalysis = body.value("is_analysis", false);
    input.hintUsed = body.value("hint_used", false);
    input.uciMoves = body.value("uci_moves", std::string(""));
    input.sanMoves = body.value("san_moves", std::string(""));
    input.movesCount = body.value("moves_count", 0);
    chessRepo->appendMove(userId, input);
    nlohmann::json payload = {{"success", true},
                              {"data", nlohmann::json::object()}};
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
ChessSessionController::handleGetActive(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json active = chessRepo->getActiveSession(userId);
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"session", active},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to load active session"})");
    return resp;
  }
}

StringHttpResponse
ChessSessionController::handleSessionAbandon(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t sessionId = body.value("session_id", int64_t{0});
    chessRepo->abandonSession(userId, sessionId);
    nlohmann::json payload = {{"success", true},
                              {"data", nlohmann::json::object()}};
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
    int level = body.value("level", 1);
    std::string result = body.value("result", std::string("DRAW"));
    int64_t score = body.value("score", int64_t{0});
    int movesCount = body.value("moves_count", 0);
    std::string uciMoves = body.value("uci_moves", std::string(""));
    std::string sanMoves = body.value("san_moves", std::string(""));
    chessRepo->finishSession(userId, sessionId, result, score, movesCount,
                             uciMoves, sanMoves);
    RatingChangeResult ratingChange;
    if (level >= 1) {
      ChessLevelConfig cfg = ChessLevelProvider::getConfig(level);
      double actual = result == "WIN" ? 1.0 : (result == "LOSS" ? 0.0 : 0.5);
      ratingChange = ratingRepo->updateBotRating(userId, cfg.approxElo, actual);
    } else {
      UserChessRatings r = ratingRepo->getRatings(userId);
      ratingChange.newRating = r.botElo;
      ratingChange.delta = 0;
      ratingChange.allRatings = r;
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"bot_elo", ratingChange.newRating},
          {"rating_delta", ratingChange.delta},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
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
ChessSessionController::handleGetGames(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json games = chessRepo->getUserChessGames(userId, 40);
    nlohmann::json stats = chessRepo->getUserChessStats(userId);
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"games", games},
          {"stats", stats},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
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
ChessSessionController::handleGetRatings(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data", {{"ratings", ratingRepo->getRatingsJson(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to load ratings"})");
    return resp;
  }
}

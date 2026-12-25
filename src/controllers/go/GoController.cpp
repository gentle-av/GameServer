#include "controllers/go/GoController.h"
#include <nlohmann/json.hpp>
#include <utility>

namespace {
StringHttpResponse makeJsonResponse(int statusCode,
                                    const nlohmann::json &body) {
  StringHttpResponse res;
  res.setStatus(statusCode);
  res.setJsonContent(body.dump());
  return res;
}
std::vector<GoMoveInput> parseMovesArray(const nlohmann::json &payload) {
  std::vector<GoMoveInput> moves;
  if (!payload.contains("moves") || !payload["moves"].is_array()) {
    return moves;
  }
  for (const auto &item : payload["moves"]) {
    if (!item.is_object()) {
      continue;
    }
    GoMoveInput move;
    move.color = item.value("color", "");
    move.vertex = item.value("vertex", "");
    if (!move.color.empty() && !move.vertex.empty()) {
      moves.push_back(std::move(move));
    }
  }
  return moves;
}
} // namespace

GoController::GoController(std::shared_ptr<GoEngine> engine,
                           std::shared_ptr<GoSessionRepository> sessionRepo)
    : engine(std::move(engine)), sessionRepo(std::move(sessionRepo)) {}

void GoController::registerRoutes(App &app) {
  app.post("/api/go/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.post("/api/go/score",
           [this](const StringHttpRequest &req) { return handleScore(req); });
  app.post("/api/go/session/start", [this](const StringHttpRequest &req) {
    return handleStartSession(req);
  });
  app.post("/api/go/session/move",
           [this](const StringHttpRequest &req) { return handleLogMove(req); });
  app.post("/api/go/session/finish", [this](const StringHttpRequest &req) {
    return handleFinishSession(req);
  });
  app.get("/api/go/session/active", [this](const StringHttpRequest &req) {
    return handleGetActiveSession(req);
  });
  app.get("/api/go/history", [this](const StringHttpRequest &req) {
    return handleGetHistory(req);
  });
  app.get("/api/go/history/detail", [this](const StringHttpRequest &req) {
    return handleGetSessionDetail(req);
  });
}

int64_t GoController::resolveUserId(const StringHttpRequest &req) const {
  try {
    return std::stoll(req.getParam("auth_user_id", "0"));
  } catch (...) {
    return 0;
  }
}

StringHttpResponse GoController::handleMove(const StringHttpRequest &req) {
  nlohmann::json payload;
  try {
    payload = nlohmann::json::parse(req.getBodyString());
  } catch (...) {
    return makeJsonResponse(
        400, {{"success", false}, {"error", "Некорректный JSON"}});
  }
  int boardSize = payload.value("board_size", 9);
  int level = payload.value("level", 3);
  double komi = payload.value("komi", 6.5);
  std::string botColor = payload.value("bot_color", "white");
  auto moves = parseMovesArray(payload);
  GoMoveResult res =
      engine->computeBestMove(boardSize, level, komi, botColor, moves);
  if (!res.success) {
    return makeJsonResponse(500, {{"success", false}, {"error", res.error}});
  }
  return makeJsonResponse(200,
                          {{"success", true}, {"data", {{"move", res.move}}}});
}

StringHttpResponse GoController::handleScore(const StringHttpRequest &req) {
  nlohmann::json payload;
  try {
    payload = nlohmann::json::parse(req.getBodyString());
  } catch (...) {
    return makeJsonResponse(
        400, {{"success", false}, {"error", "Некорректный JSON"}});
  }
  int boardSize = payload.value("board_size", 9);
  double komi = payload.value("komi", 6.5);
  auto moves = parseMovesArray(payload);
  GoScoreResult res = engine->estimateScore(boardSize, komi, moves);
  if (!res.success) {
    return makeJsonResponse(500, {{"success", false}, {"error", res.error}});
  }
  return makeJsonResponse(200, {{"success", true},
                                {"data",
                                 {{"score_text", res.scoreText},
                                  {"winner", res.winner},
                                  {"margin", res.margin}}}});
}

StringHttpResponse
GoController::handleStartSession(const StringHttpRequest &req) {
  int64_t userId = resolveUserId(req);
  if (userId <= 0) {
    return makeJsonResponse(401,
                            {{"success", false}, {"error", "Не авторизован"}});
  }
  nlohmann::json payload;
  try {
    payload = nlohmann::json::parse(req.getBodyString());
  } catch (...) {
    return makeJsonResponse(
        400, {{"success", false}, {"error", "Некорректный JSON"}});
  }
  int boardSize = payload.value("board_size", 9);
  int level = payload.value("level", 3);
  double komi = payload.value("komi", 6.5);
  std::string playerColor = payload.value("player_color", "black");
  bool twoPlayers = payload.value("two_players", false);
  int64_t sessionId = sessionRepo->createSession(userId, boardSize, level, komi,
                                                 playerColor, twoPlayers);
  if (sessionId <= 0) {
    return makeJsonResponse(
        500, {{"success", false}, {"error", "Ошибка создания сессии"}});
  }
  return makeJsonResponse(
      200, {{"success", true}, {"data", {{"session_id", sessionId}}}});
}

StringHttpResponse GoController::handleLogMove(const StringHttpRequest &req) {
  int64_t userId = resolveUserId(req);
  if (userId <= 0) {
    return makeJsonResponse(401,
                            {{"success", false}, {"error", "Не авторизован"}});
  }
  nlohmann::json payload;
  try {
    payload = nlohmann::json::parse(req.getBodyString());
  } catch (...) {
    return makeJsonResponse(
        400, {{"success", false}, {"error", "Некорректный JSON"}});
  }
  int64_t sessionId = payload.value("session_id", int64_t{0});
  int moveNumber = payload.value("move_number", 0);
  std::string color = payload.value("color", "");
  std::string vertex = payload.value("vertex", "");
  int capturedCount = payload.value("captured_count", 0);
  int thinkMs = payload.value("think_ms", 0);
  int blackCaptures = payload.value("black_captures", 0);
  int whiteCaptures = payload.value("white_captures", 0);
  bool ok = sessionRepo->appendMove(sessionId, userId, moveNumber, color,
                                    vertex, capturedCount, thinkMs,
                                    blackCaptures, whiteCaptures);
  if (!ok) {
    return makeJsonResponse(
        500, {{"success", false}, {"error", "Ошибка записи хода"}});
  }
  return makeJsonResponse(200, {{"success", true}});
}

StringHttpResponse
GoController::handleFinishSession(const StringHttpRequest &req) {
  int64_t userId = resolveUserId(req);
  if (userId <= 0) {
    return makeJsonResponse(401,
                            {{"success", false}, {"error", "Не авторизован"}});
  }
  nlohmann::json payload;
  try {
    payload = nlohmann::json::parse(req.getBodyString());
  } catch (...) {
    return makeJsonResponse(
        400, {{"success", false}, {"error", "Некорректный JSON"}});
  }
  int64_t sessionId = payload.value("session_id", int64_t{0});
  std::string status = payload.value("status", "finished");
  std::string winner = payload.value("winner", "");
  std::string scoreText = payload.value("score_text", "");
  int blackCaptures = payload.value("black_captures", 0);
  int whiteCaptures = payload.value("white_captures", 0);
  bool ok = sessionRepo->finishSession(sessionId, userId, status, winner,
                                       scoreText, blackCaptures, whiteCaptures);
  if (!ok) {
    return makeJsonResponse(
        500, {{"success", false}, {"error", "Ошибка завершения сессии"}});
  }
  return makeJsonResponse(200, {{"success", true}});
}

StringHttpResponse
GoController::handleGetActiveSession(const StringHttpRequest &req) {
  int64_t userId = resolveUserId(req);
  if (userId <= 0) {
    return makeJsonResponse(401,
                            {{"success", false}, {"error", "Не авторизован"}});
  }
  nlohmann::json session = sessionRepo->getActiveSession(userId);
  return makeJsonResponse(200, {{"success", true}, {"data", session}});
}

StringHttpResponse
GoController::handleGetHistory(const StringHttpRequest &req) {
  int64_t userId = resolveUserId(req);
  if (userId <= 0) {
    return makeJsonResponse(401,
                            {{"success", false}, {"error", "Не авторизован"}});
  }
  nlohmann::json list = sessionRepo->getHistoryList(userId, 40);
  return makeJsonResponse(200, {{"success", true}, {"data", list}});
}

StringHttpResponse
GoController::handleGetSessionDetail(const StringHttpRequest &req) {
  int64_t userId = resolveUserId(req);
  if (userId <= 0) {
    return makeJsonResponse(401,
                            {{"success", false}, {"error", "Не авторизован"}});
  }
  int64_t sessionId = 0;
  try {
    sessionId = std::stoll(req.getQuery("id", "0"));
  } catch (...) {
    return makeJsonResponse(400,
                            {{"success", false}, {"error", "Некорректный id"}});
  }
  nlohmann::json detail = sessionRepo->getSessionDetails(sessionId, userId);
  if (detail.is_null()) {
    return makeJsonResponse(
        404, {{"success", false}, {"error", "Партия не найдена"}});
  }
  return makeJsonResponse(200, {{"success", true}, {"data", detail}});
}

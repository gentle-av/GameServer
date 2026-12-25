#include "controllers/go/GoController.h"
#include <nlohmann/json.hpp>
#include <utility>

namespace {
StringHttpResponse makeJsonResponse(int statusCode,
                                    const nlohmann::json &body) {
  StringHttpResponse res(statusCode);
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

GoController::GoController(std::shared_ptr<GoEngine> engine)
    : engine(std::move(engine)) {}

void GoController::registerRoutes(App &app) {
  app.post("/api/go/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.post("/api/go/score",
           [this](const StringHttpRequest &req) { return handleScore(req); });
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

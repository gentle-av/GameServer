#include "controllers/ChessController.h"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

ChessController::ChessController(std::shared_ptr<ChessEngine> engine)
    : engine_(std::move(engine)) {}

void ChessController::registerRoutes(App &app) {
  app.post("/api/chess/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.get("/api/chess/levels",
          [this](const StringHttpRequest &req) { return handleLevels(req); });
}

StringHttpResponse ChessController::handleMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    auto body = nlohmann::json::parse(req.getBodyString());
    int level = body.value("level", 1);
    std::string fen = body.value("fen", std::string());
    std::vector<std::string> moves;
    if (body.contains("moves") && body["moves"].is_array()) {
      for (const auto &item : body["moves"]) {
        if (item.is_string()) {
          moves.push_back(item.get<std::string>());
        }
      }
    }
    ChessMoveResult res = engine_->computeBestMove(level, moves, fen);
    if (!res.success) {
      resp.setStatus(400);
      nlohmann::json err = {{"success", false}, {"error", res.error}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    nlohmann::json payload = {{"success", true},
                              {"data",
                               {{"move", res.bestMove},
                                {"ponder", res.ponderMove},
                                {"engine_title", res.engineName},
                                {"approx_elo", res.approxElo}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON payload"})");
    return resp;
  }
}

StringHttpResponse ChessController::handleLevels(const StringHttpRequest &req) {
  (void)req;
  StringHttpResponse resp;
  nlohmann::json list = nlohmann::json::array();
  for (int lvl = 1; lvl <= 20; ++lvl) {
    ChessLevelConfig cfg = engine_->getLevelConfig(lvl);
    list.push_back(
        {{"level", cfg.level},
         {"title", cfg.title},
         {"approx_elo", cfg.approxElo},
         {"engine", cfg.limitStrength ? "Stockfish" : "Fairy-Stockfish"}});
  }
  nlohmann::json payload = {{"success", true}, {"data", list}};
  resp.setStatus(200);
  resp.setJsonContent(payload.dump());
  return resp;
}

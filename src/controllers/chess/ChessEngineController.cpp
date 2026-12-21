#include "controllers/chess/ChessEngineController.h"
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

ChessEngineController::ChessEngineController(
    std::shared_ptr<ChessEngine> engine,
    std::shared_ptr<ChessSessionRepository> sessionRepo)
    : engine(std::move(engine)), sessionRepo(std::move(sessionRepo)) {}

void ChessEngineController::registerRoutes(App &app) {
  app.post("/api/chess/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.post("/api/chess/evaluate", [this](const StringHttpRequest &req) {
    return handleEvaluateMove(req);
  });
  app.post("/api/chess/analyze",
           [this](const StringHttpRequest &req) { return handleAnalyze(req); });
  app.get("/api/chess/levels",
          [this](const StringHttpRequest &req) { return handleLevels(req); });
}

StringHttpResponse
ChessEngineController::handleMove(const StringHttpRequest &req) {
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
    ChessMoveResult res = engine->computeBestMove(level, moves, fen);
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
                                {"approx_elo", res.approxElo},
                                {"eval_cp", res.evalCp}}}};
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
ChessEngineController::handleEvaluateMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int level = body.value("level", 1);
    int64_t sessionId = body.value("session_id", int64_t{0});
    int ply = body.value("ply", 0);
    std::string playerMove = body.value("player_move", std::string());
    std::vector<std::string> movesBefore;
    if (body.contains("moves_before") && body["moves_before"].is_array()) {
      for (const auto &item : body["moves_before"]) {
        if (item.is_string()) {
          movesBefore.push_back(item.get<std::string>());
        }
      }
    }
    ChessMoveEvalResult eval =
        engine->evaluatePlayerMove(level, movesBefore, playerMove);
    if (!eval.success) {
      resp.setStatus(400);
      nlohmann::json err = {{"success", false}, {"error", eval.error}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    if (sessionId > 0 && ply > 0) {
      sessionRepo->updateMoveEval(userId, sessionId, ply, eval.evalAfterCp,
                                  eval.cpLoss, eval.points, eval.quality);
    }
    nlohmann::json payload = {{"success", true},
                              {"data",
                               {{"eval_before_cp", eval.evalBeforeCp},
                                {"eval_after_cp", eval.evalAfterCp},
                                {"cp_loss", eval.cpLoss},
                                {"points", eval.points},
                                {"quality", eval.quality},
                                {"best_move", eval.bestMove}}}};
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
ChessEngineController::handleAnalyze(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    auto body = nlohmann::json::parse(req.getBodyString());
    int multiPv = body.value("multipv", 3);
    int moveTimeMs = body.value("movetime_ms", 320);
    std::vector<std::string> moves;
    if (body.contains("moves") && body["moves"].is_array()) {
      for (const auto &item : body["moves"]) {
        if (item.is_string()) {
          moves.push_back(item.get<std::string>());
        }
      }
    }
    ChessAnalysisResult res =
        engine->analyzePosition(moves, multiPv, moveTimeMs);
    if (!res.success) {
      resp.setStatus(400);
      nlohmann::json err = {{"success", false}, {"error", res.error}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    nlohmann::json linesJson = nlohmann::json::array();
    for (const auto &line : res.lines) {
      linesJson.push_back({{"rank", line.rank},
                           {"score_cp", line.scoreCp},
                           {"mate_in", line.mateIn},
                           {"best_move", line.bestMove},
                           {"pv", line.pv}});
    }
    nlohmann::json payload = {{"success", true},
                              {"data", {{"lines", linesJson}}}};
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
ChessEngineController::handleLevels(const StringHttpRequest &req) {
  (void)req;
  StringHttpResponse resp;
  nlohmann::json list = nlohmann::json::array();
  for (int lvl = 1; lvl <= 24; ++lvl) {
    ChessLevelConfig cfg = engine->getLevelConfig(lvl);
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

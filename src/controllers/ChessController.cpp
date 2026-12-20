#include "controllers/ChessController.h"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

ChessController::ChessController(std::shared_ptr<ChessEngine> engine,
                                 std::shared_ptr<StatsDatabase> statsDb)
    : engine_(std::move(engine)), statsDb_(std::move(statsDb)) {}

void ChessController::registerRoutes(App &app) {
  app.post("/api/chess/move",
           [this](const StringHttpRequest &req) { return handleMove(req); });
  app.post("/api/chess/evaluate", [this](const StringHttpRequest &req) {
    return handleEvaluateMove(req);
  });
  app.post("/api/chess/analyze",
           [this](const StringHttpRequest &req) { return handleAnalyze(req); });
  app.get("/api/chess/levels",
          [this](const StringHttpRequest &req) { return handleLevels(req); });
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
  app.post("/api/chess/pvp/challenge", [this](const StringHttpRequest &req) {
    return handlePvpChallenge(req);
  });
  app.get("/api/chess/pvp/state",
          [this](const StringHttpRequest &req) { return handlePvpState(req); });
  app.post("/api/chess/pvp/respond", [this](const StringHttpRequest &req) {
    return handlePvpRespond(req);
  });
  app.post("/api/chess/pvp/move",
           [this](const StringHttpRequest &req) { return handlePvpMove(req); });
  app.post("/api/chess/pvp/resign", [this](const StringHttpRequest &req) {
    return handlePvpResign(req);
  });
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
ChessController::handleEvaluateMove(const StringHttpRequest &req) {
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
        engine_->evaluatePlayerMove(level, movesBefore, playerMove);
    if (!eval.success) {
      resp.setStatus(400);
      nlohmann::json err = {{"success", false}, {"error", eval.error}};
      resp.setJsonContent(err.dump());
      return resp;
    }
    if (sessionId > 0 && ply > 0) {
      statsDb_->updateChessMoveEval(userId, sessionId, ply, eval.evalAfterCp,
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

StringHttpResponse ChessController::handleLevels(const StringHttpRequest &req) {
  (void)req;
  StringHttpResponse resp;
  nlohmann::json list = nlohmann::json::array();
  for (int lvl = 1; lvl <= 24; ++lvl) {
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

StringHttpResponse
ChessController::handleStartSession(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int level = body.value("level", 1);
    std::string playerColor = body.value("player_color", std::string("w"));
    int64_t sessionId = statsDb_->startChessSession(userId, level, playerColor);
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
ChessController::handleRecordMove(const StringHttpRequest &req) {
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
    if (!statsDb_->appendChessMove(userId, input)) {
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
ChessController::handleActiveSession(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data", {{"session", statsDb_->getActiveChessSession(userId)}}}};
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
ChessController::handleAbandonSession(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    int64_t sessionId = 0;
    if (!req.getBodyString().empty()) {
      auto body = nlohmann::json::parse(req.getBodyString());
      sessionId = body.value("session_id", int64_t{0});
    }
    statsDb_->abandonChessSession(userId, sessionId);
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
ChessController::handleSaveGame(const StringHttpRequest &req) {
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
    if (!statsDb_->finishChessSession(userId, sessionId, result, score,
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
ChessController::handleListGames(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"games", statsDb_->getUserChessGames(userId, 30)},
          {"stats", statsDb_->getUserChessStats(userId)}}}};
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
ChessController::handleChessStats(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data", {{"stats", statsDb_->getUserChessStats(userId)}}}};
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

StringHttpResponse
ChessController::handleAnalyze(const StringHttpRequest &req) {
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
        engine_->analyzePosition(moves, multiPv, moveTimeMs);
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
ChessController::handlePvpChallenge(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t targetUserId = body.value("target_user_id", int64_t{0});
    std::string color = body.value("color", std::string("w"));
    std::string err;
    int64_t challengeId =
        statsDb_->createPvpChallenge(userId, targetUserId, color, err);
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
ChessController::handlePvpState(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {{"success", true},
                              {"data", statsDb_->getPvpState(userId)}};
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
ChessController::handlePvpRespond(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t challengeId = body.value("challenge_id", int64_t{0});
    std::string action = body.value("action", std::string("decline"));
    bool accept = action == "accept";
    std::string err;
    nlohmann::json matchObj =
        statsDb_->respondPvpChallenge(userId, challengeId, accept, err);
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
ChessController::handlePvpMove(const StringHttpRequest &req) {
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
    nlohmann::json matchObj = statsDb_->submitPvpMove(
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
ChessController::handlePvpResign(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t matchId = body.value("match_id", int64_t{0});
    if (!statsDb_->resignPvpMatch(userId, matchId)) {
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

#include "controllers/chess/ChessPuzzleController.h"
#include <array>
#include <chrono>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

ChessPuzzleController::ChessPuzzleController(
    std::shared_ptr<ChessPuzzleRepository> puzzleRepo,
    std::shared_ptr<ChessPuzzleGenerator> generator,
    std::shared_ptr<ChessRatingRepository> ratingRepo,
    std::shared_ptr<ChessEngine> engine)
    : puzzleRepo(std::move(puzzleRepo)), generator(std::move(generator)),
      ratingRepo(std::move(ratingRepo)), engine(std::move(engine)) {}

ChessPuzzleController::~ChessPuzzleController() { stopBackgroundSeeder(); }

void ChessPuzzleController::registerRoutes(App &app) {
  app.get("/api/chess/puzzles/next",
          [this](const StringHttpRequest &req) { return handleNext(req); });
  app.post("/api/chess/puzzles/verify", [this](const StringHttpRequest &req) {
    return handleVerifyMove(req);
  });
  app.post("/api/chess/puzzles/attempt",
           [this](const StringHttpRequest &req) { return handleAttempt(req); });
}

void ChessPuzzleController::startBackgroundSeeder() {
  stopBackgroundSeeder();
  seederThread = std::jthread([this](std::stop_token st) { seedLoop(st); });
}

void ChessPuzzleController::stopBackgroundSeeder() {
  if (seederThread.joinable()) {
    seederThread.request_stop();
    seederThread.join();
  }
}

void ChessPuzzleController::seedLoop(std::stop_token stopToken) {
  const std::array<std::string, 4> categories = {"MATE_1", "MATE_2", "MATE_3",
                                                 "WIN_PIECE"};
  const int targetPerCategory = 20;
  while (!stopToken.stop_requested()) {
    if (engine->hasActivePlayerRequests()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      continue;
    }
    std::string needCategory;
    for (const auto &cat : categories) {
      if (puzzleRepo->countByCategory(cat) < targetPerCategory) {
        needCategory = cat;
        break;
      }
    }
    if (needCategory.empty()) {
      for (int i = 0; i < 30 && !stopToken.stop_requested(); ++i) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
      }
      continue;
    }
    auto batch = generator->generateBatch(needCategory, 1);
    if (!batch.empty()) {
      puzzleRepo->saveBankPuzzles(batch);
    }
    for (int i = 0; i < 15 && !stopToken.stop_requested(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
}

StringHttpResponse
ChessPuzzleController::handleNext(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    std::string phase = req.getQuery("phase", "ALL");
    int64_t excludeId = std::stoll(req.getQuery("exclude_id", "0"));
    nlohmann::json puzzle = puzzleRepo->getNextPuzzle(userId, phase, excludeId);
    if (puzzle.is_null()) {
      auto fresh = generator->generateBatch(phase, 2);
      puzzleRepo->saveBankPuzzles(fresh);
      puzzle = puzzleRepo->getNextPuzzle(userId, phase, excludeId);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"puzzle", puzzle},
          {"solved_count", puzzleRepo->getSolvedCount(userId)},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Failed to load puzzle"})");
    return resp;
  }
}

StringHttpResponse
ChessPuzzleController::handleVerifyMove(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    auto body = nlohmann::json::parse(req.getBodyString());
    std::string fen = body.value("fen", std::string(""));
    std::string category = body.value("phase", std::string("WIN_PIECE"));
    int playerStep = body.value("player_step", 1);
    std::vector<std::string> moves;
    if (body.contains("moves") && body["moves"].is_array()) {
      for (const auto &item : body["moves"]) {
        if (item.is_string()) {
          moves.push_back(item.get<std::string>());
        }
      }
    }
    ChessAnalysisResult analysis = engine->analyzePosition(moves, 1, 220, fen);
    if (!analysis.success) {
      resp.setStatus(400);
      resp.setJsonContent(R"({"success":false,"error":"Analysis failed"})");
      return resp;
    }
    if (analysis.lines.empty()) {
      nlohmann::json payload = {
          {"success", true},
          {"data", {{"valid", true}, {"solved", true}, {"reply_uci", ""}}}};
      resp.setStatus(200);
      resp.setJsonContent(payload.dump());
      return resp;
    }
    const auto &oppLine = analysis.lines[0];
    int playerMateIn = -oppLine.mateIn;
    int playerEvalCp = -oppLine.scoreCp;
    bool valid = false;
    bool solved = false;
    if (category == "MATE_1") {
      valid = (playerMateIn == 0 && oppLine.bestMove.empty());
      solved = valid;
    } else if (category == "MATE_2") {
      int requiredMate = 2 - playerStep;
      if (requiredMate <= 0) {
        valid = (oppLine.bestMove.empty());
        solved = valid;
      } else {
        valid = (playerMateIn >= 1 && playerMateIn <= requiredMate);
        solved = false;
      }
    } else if (category == "MATE_3") {
      int requiredMate = 3 - playerStep;
      if (requiredMate <= 0) {
        valid = (oppLine.bestMove.empty());
        solved = valid;
      } else {
        valid = (playerMateIn >= 1 && playerMateIn <= requiredMate);
        solved = false;
      }
    } else {
      valid = (playerMateIn > 0) || (playerEvalCp >= 250);
      solved = valid && (playerStep >= 2 || playerMateIn == 1);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"valid", valid},
          {"solved", solved},
          {"reply_uci", valid && !solved ? oppLine.bestMove : ""}}}};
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
ChessPuzzleController::handleAttempt(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t puzzleId = body.value("puzzle_id", int64_t{0});
    bool solved = body.value("solved", false);
    int puzzleRating = puzzleRepo->getPuzzleRating(puzzleId);
    puzzleRepo->recordAttempt(userId, puzzleId, solved);
    RatingChangeResult ratingRes =
        ratingRepo->updatePuzzleRating(userId, puzzleRating, solved);
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"solved_count", puzzleRepo->getSolvedCount(userId)},
          {"puzzle_elo", ratingRes.newRating},
          {"rating_delta", ratingRes.delta},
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

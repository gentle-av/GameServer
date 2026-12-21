#include "controllers/chess/ChessPuzzleController.h"
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

ChessPuzzleController::ChessPuzzleController(
    std::shared_ptr<ChessPuzzleRepository> puzzleRepo,
    std::shared_ptr<ChessPuzzleGenerator> generator,
    std::shared_ptr<ChessRatingRepository> ratingRepo)
    : puzzleRepo(std::move(puzzleRepo)), generator(std::move(generator)),
      ratingRepo(std::move(ratingRepo)) {}

void ChessPuzzleController::registerRoutes(App &app) {
  app.post("/api/chess/puzzles/generate", [this](const StringHttpRequest &req) {
    return handleGenerate(req);
  });
  app.get("/api/chess/puzzles/next",
          [this](const StringHttpRequest &req) { return handleNext(req); });
  app.post("/api/chess/puzzles/attempt",
           [this](const StringHttpRequest &req) { return handleAttempt(req); });
  app.get("/api/chess/puzzles/summary",
          [this](const StringHttpRequest &req) { return handleSummary(req); });
}

StringHttpResponse
ChessPuzzleController::handleGenerate(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto games = puzzleRepo->getGamesWithMistakes(userId, 5);
    int createdTotal = 0;
    for (const auto &game : games) {
      auto candidates = generator->extractFromMistakes(
          game.gameId, game.level, game.playerColor, game.uciMoves,
          game.mistakePlies, 4);
      createdTotal += puzzleRepo->saveGeneratedPuzzles(userId, candidates);
    }
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"scanned_games", games.size()},
          {"created", createdTotal},
          {"summary", puzzleRepo->getSummary(userId)},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to generate puzzles"})");
    return resp;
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
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"puzzle", puzzle},
          {"summary", puzzleRepo->getSummary(userId)},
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
ChessPuzzleController::handleAttempt(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    auto body = nlohmann::json::parse(req.getBodyString());
    int64_t puzzleId = body.value("puzzle_id", int64_t{0});
    bool solved = body.value("solved", false);
    int puzzleRating = puzzleRepo->getPuzzleRating(userId, puzzleId);
    puzzleRepo->recordAttempt(userId, puzzleId, solved);
    RatingChangeResult ratingRes =
        ratingRepo->updatePuzzleRating(userId, puzzleRating, solved);
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"summary", puzzleRepo->getSummary(userId)},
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

StringHttpResponse
ChessPuzzleController::handleSummary(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    nlohmann::json payload = {
        {"success", true},
        {"data",
         {{"summary", puzzleRepo->getSummary(userId)},
          {"ratings", ratingRepo->getRatingsJson(userId)}}}};
    resp.setStatus(200);
    resp.setJsonContent(payload.dump());
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(
        R"({"success":false,"error":"Failed to load summary"})");
    return resp;
  }
}

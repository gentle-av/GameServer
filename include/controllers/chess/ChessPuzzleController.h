#pragma once

#include "chess/ChessEngine.h"
#include "chess/ChessPuzzleGenerator.h"
#include "db/stats/ChessPuzzleRepository.h"
#include "db/stats/ChessRatingRepository.h"
#include <html-server/app/App.h>
#include <memory>
#include <stop_token>
#include <thread>

class ChessPuzzleController {
public:
  ChessPuzzleController(std::shared_ptr<ChessPuzzleRepository> puzzleRepo,
                        std::shared_ptr<ChessPuzzleGenerator> generator,
                        std::shared_ptr<ChessRatingRepository> ratingRepo,
                        std::shared_ptr<ChessEngine> engine);
  ~ChessPuzzleController();
  void registerRoutes(App &app);
  void startBackgroundSeeder();
  void stopBackgroundSeeder();

private:
  void seedLoop(std::stop_token stopToken);
  StringHttpResponse handleNext(const StringHttpRequest &req);
  StringHttpResponse handleVerifyMove(const StringHttpRequest &req);
  StringHttpResponse handleAttempt(const StringHttpRequest &req);
  std::shared_ptr<ChessPuzzleRepository> puzzleRepo;
  std::shared_ptr<ChessPuzzleGenerator> generator;
  std::shared_ptr<ChessRatingRepository> ratingRepo;
  std::shared_ptr<ChessEngine> engine;
  std::jthread seederThread;
};

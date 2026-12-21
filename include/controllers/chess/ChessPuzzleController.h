#pragma once

#include "chess/ChessPuzzleGenerator.h"
#include "db/stats/ChessPuzzleRepository.h"
#include "db/stats/ChessRatingRepository.h"
#include <html-server/app/App.h>
#include <memory>

class ChessPuzzleController {
public:
  ChessPuzzleController(std::shared_ptr<ChessPuzzleRepository> puzzleRepo,
                        std::shared_ptr<ChessPuzzleGenerator> generator,
                        std::shared_ptr<ChessRatingRepository> ratingRepo);
  void registerRoutes(App &app);

private:
  StringHttpResponse handleGenerate(const StringHttpRequest &req);
  StringHttpResponse handleNext(const StringHttpRequest &req);
  StringHttpResponse handleAttempt(const StringHttpRequest &req);
  StringHttpResponse handleSummary(const StringHttpRequest &req);
  std::shared_ptr<ChessPuzzleRepository> puzzleRepo;
  std::shared_ptr<ChessPuzzleGenerator> generator;
  std::shared_ptr<ChessRatingRepository> ratingRepo;
};

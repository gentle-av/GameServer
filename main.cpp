#include "chess/ChessEngine.h"
#include "chess/ChessPuzzleGenerator.h"
#include "controllers/auth/AuthController.h"
#include "controllers/auth/PresenceController.h"
#include "controllers/chess/ChessEngineController.h"
#include "controllers/chess/ChessPuzzleController.h"
#include "controllers/chess/ChessPvpController.h"
#include "controllers/chess/ChessSessionController.h"
#include "controllers/dungeon/DungeonAudioController.h"
#include "controllers/go/GoController.h"
#include "controllers/stats/StatsController.h"
#include "db/auth/UserRepository.h"
#include "db/core/DatabaseConnection.h"
#include "db/stats/ChessPuzzleRepository.h"
#include "db/stats/ChessPvpRepository.h"
#include "db/stats/ChessRatingRepository.h"
#include "db/stats/ChessSessionRepository.h"
#include "db/stats/GameStatsRepository.h"
#include "db/stats/GoSessionRepository.h"
#include "go/GoEngine.h"
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <html-server/app/App.h>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
std::unique_ptr<App> app;
std::atomic<bool> running{true};

void signalHandler(int) {
  running = false;
  if (app) {
    app->stop();
  }
}

int main() {
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);
  try {
    int port = 9094;
    std::string staticDir = "/home/avr/.local/html/Games";
    const char *homeEnv = std::getenv("HOME");
    std::string dbPath = std::string(homeEnv ? homeEnv : "/home/avr") +
                         "/.local/share/gameserver/users.db";
    auto dbConnection = std::make_shared<DatabaseConnection>(dbPath);
    if (!dbConnection->isOpen()) {
      std::cerr << "Failed to open database at " << dbPath << '\n';
      return 1;
    }
    auto userRepo = std::make_shared<UserRepository>(dbConnection);
    auto statsRepo = std::make_shared<GameStatsRepository>(dbConnection);
    auto chessSessionRepo =
        std::make_shared<ChessSessionRepository>(dbConnection);
    auto chessPvpRepo = std::make_shared<ChessPvpRepository>(dbConnection);
    auto chessPuzzleRepo =
        std::make_shared<ChessPuzzleRepository>(dbConnection);
    auto chessRatingRepo =
        std::make_shared<ChessRatingRepository>(dbConnection);
    auto goSessionRepo = std::make_shared<GoSessionRepository>(dbConnection);
    auto chessEngine = std::make_shared<ChessEngine>();
    auto chessPuzzleGenerator =
        std::make_shared<ChessPuzzleGenerator>(chessEngine);
    auto presenceController = std::make_shared<PresenceController>();
    app = std::make_unique<App>();
    app->setPort(port)
        .setDocumentRoot(staticDir)
        .setStaticDirectory(staticDir)
        .setIndexFile("index.html");
    AuthController authController(userRepo, presenceController);
    authController.registerRoutes(*app);
    presenceController->registerRoutes(*app);
    StatsController statsController(statsRepo);
    statsController.registerRoutes(*app);
    ChessEngineController chessEngineController(chessEngine, chessSessionRepo);
    chessEngineController.registerRoutes(*app);
    ChessSessionController chessSessionController(chessSessionRepo,
                                                  chessRatingRepo);
    chessSessionController.registerRoutes(*app);
    ChessPvpController chessPvpController(chessPvpRepo, chessRatingRepo);
    chessPvpController.registerRoutes(*app);
    ChessPuzzleController chessPuzzleController(
        chessPuzzleRepo, chessPuzzleGenerator, chessRatingRepo, chessEngine);
    chessPuzzleController.registerRoutes(*app);
    chessPuzzleController.startBackgroundSeeder();
    DungeonAudioController dungeonAudioController(staticDir + "/media/levels");
    dungeonAudioController.registerRoutes(*app);
    auto goEngine = std::make_shared<GoEngine>();
    auto goController = std::make_shared<GoController>(goEngine, goSessionRepo);
    goController->registerRoutes(*app);
    if (!app->start()) {
      chessPuzzleController.stopBackgroundSeeder();
      std::cerr << "Failed to start Game Server on port " << port << '\n';
      return 1;
    }
    std::cout << "Game Server running on http://127.0.0.1:" << port << '\n';
    app->printEndpoints();
    while (running.load() && app->isRunning()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    chessPuzzleController.stopBackgroundSeeder();
    std::cout << "Game Server stopped successfully" << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "Fatal error: " << e.what() << '\n';
    return 1;
  }
}

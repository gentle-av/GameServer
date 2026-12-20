#include "chess/ChessEngine.h"
#include "controllers/AuthController.h"
#include "controllers/ChessController.h"
#include "controllers/PresenceController.h"
#include "controllers/StatsController.h"
#include "db/StatsDatabase.h"
#include "db/UserDatabase.h"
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
    auto userDb = std::make_shared<UserDatabase>(dbPath);
    if (!userDb->isOpen()) {
      std::cerr << "Failed to open user database at " << dbPath << '\n';
      return 1;
    }
    auto statsDb = std::make_shared<StatsDatabase>(dbPath);
    if (!statsDb->isOpen()) {
      std::cerr << "Failed to open stats database at " << dbPath << '\n';
      return 1;
    }
    auto chessEngine = std::make_shared<ChessEngine>();
    auto presenceController = std::make_shared<PresenceController>();
    app = std::make_unique<App>();
    app->setPort(port)
        .setDocumentRoot(staticDir)
        .setStaticDirectory(staticDir)
        .setIndexFile("index.html");
    AuthController authController(userDb, presenceController);
    authController.registerRoutes(*app);
    presenceController->registerRoutes(*app);
    StatsController statsController(statsDb);
    statsController.registerRoutes(*app);
    ChessController chessController(chessEngine, statsDb);
    chessController.registerRoutes(*app);
    if (!app->start()) {
      std::cerr << "Failed to start Game Server on port " << port << '\n';
      return 1;
    }
    std::cout << "Game Server running on http://127.0.0.1:" << port << '\n';
    app->printEndpoints();
    while (running.load() && app->isRunning()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::cout << "Game Server stopped successfully" << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "Fatal error: " << e.what() << '\n';
    return 1;
  }
}

#include "controllers/GameController.h"
#include <atomic>
#include <chrono>
#include <csignal>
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
    std::string documentRoot = "/home/avr/.local/html/Games";
    WebAppConfig appConfig;
    appConfig.port = 9094;
    appConfig.documentRoot = documentRoot;
    appConfig.staticDir = documentRoot + "/static";
    appConfig.templateDir = documentRoot + "/templates";
    appConfig.indexFile = "index.html";
    appConfig.enableCache = true;
    appConfig.charset = "utf-8";
    app = std::make_unique<App>(appConfig);
    GameController gameController(*app);
    gameController.register_routes();
    if (!app->start()) {
      std::cerr << "Failed to start server: " << app->getLastError() << '\n';
      return 1;
    }
    std::cout << "Game Server running on http://127.0.0.1:9094" << '\n';
    app->printEndpoints();
    while (running.load()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::cout << "Game Server stopped successfully" << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "Fatal error: " << e.what() << '\n';
    return 1;
  }
}

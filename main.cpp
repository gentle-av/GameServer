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
    app = std::make_unique<App>();
    app->setPort(port)
        .setDocumentRoot(staticDir)
        .setStaticDirectory(staticDir)
        .setIndexFile("index.html");
    app->auth().setAuthHandler(
        [userDb](const std::string &username,
                 const std::string &password) -> AuthResult {
          return userDb->authenticateUser(username, password);
        });
    app->auth().setRegisterHandler(
        [userDb](const RegisterRequest &request) -> RegisterResult {
          return userDb->registerUser(request);
        });
    app->useMiddleware([](StringHttpRequest &req,
                          StringHttpResponse &resp) -> bool {
      std::string path = req.getPath();
      if (path.rfind("/api/", 0) == 0 && path.rfind("/api/auth/", 0) != 0) {
        std::string token = app->auth().extractToken(req);
        std::string userId;
        std::string username;
        if (token.empty() ||
            !app->auth().validateSession(token, userId, username)) {
          resp.setStatus(401);
          resp.setJsonContent(R"({"success":false,"error":"Unauthorized"})");
          return false;
        }
        req.setParam("auth_user_id", userId);
        req.setParam("auth_username", username);
      }
      return true;
    });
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

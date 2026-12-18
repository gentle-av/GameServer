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
    int port = 9094;
    std::string staticDir = "/home/avr/.local/html/Games";
    app = std::make_unique<App>();
    app->setPort(port)
        .setDocumentRoot(staticDir)
        .setStaticDirectory(staticDir)
        .setIndexFile("index.html");
    app->auth().setAuthHandler([](const std::string &username,
                                  const std::string &password) -> AuthResult {
      if (username == "admin" && password == "admin") {
        return AuthResult::createSuccess("1", username);
      }
      return AuthResult::createFailure("Invalid username or password");
    });
    app->auth().setRegisterHandler(
        [](const RegisterRequest &req) -> RegisterResult {
          if (req.username.empty() || req.password.empty()) {
            return RegisterResult::createFailure(
                "Username and password required");
          }
          return RegisterResult::createSuccess("2", "User registered");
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

#include <SimpleHtmlServer.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
std::unique_ptr<SimpleHtmlServer> server;
std::atomic<bool> running{true};

void signalHandler(int) {
  running = false;
  if (server) {
    server->stop();
  }
}

int main() {
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);
  try {
    std::string indexPath = "/home/avr/.local/html/Games/index.html";
    int port = 9094;
    server = std::make_unique<SimpleHtmlServer>(indexPath, port);
    if (!server->start()) {
      std::cerr << "Failed to start Game Server on port " << port << '\n';
      return 1;
    }
    std::cout << "Game Server running on http://127.0.0.1:" << port << '\n';
    while (running.load() && server->isRunning()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::cout << "Game Server stopped successfully" << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "Fatal error: " << e.what() << '\n';
    return 1;
  }
}

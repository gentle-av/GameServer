#pragma once

#include <chrono>
#include <cstdint>
#include <html-server/app/App.h>
#include <mutex>
#include <string>
#include <unordered_map>

struct UserPresenceInfo {
  int64_t userId = 0;
  std::string username;
  std::string state = "active";
  std::string activity = "portal";
  std::chrono::steady_clock::time_point lastSeen;
};

class PresenceController {
public:
  PresenceController() = default;
  void registerRoutes(App &app);
  void touchUser(int64_t userId, const std::string &username);

private:
  StringHttpResponse handleUpdatePresence(const StringHttpRequest &req);
  StringHttpResponse handleGetOnlineUsers(const StringHttpRequest &req);
  void cleanupStaleUsers();
  std::unordered_map<int64_t, UserPresenceInfo> users_;
  mutable std::mutex mutex_;
  static constexpr int timeoutSeconds_ = 75;
};

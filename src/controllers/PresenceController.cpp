#include "controllers/PresenceController.h"
#include <nlohmann/json.hpp>

void PresenceController::registerRoutes(App &app) {
  app.post("/api/presence", [this](const StringHttpRequest &req) {
    return handleUpdatePresence(req);
  });
  app.get("/api/presence/online", [this](const StringHttpRequest &req) {
    return handleGetOnlineUsers(req);
  });
}

void PresenceController::touchUser(int64_t userId,
                                   const std::string &username) {
  if (userId <= 0) {
    return;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  auto now = std::chrono::steady_clock::now();
  auto &info = users_[userId];
  info.userId = userId;
  if (!username.empty()) {
    info.username = username;
  }
  if (info.state == "offline") {
    info.state = "active";
  }
  info.lastSeen = now;
}

StringHttpResponse
PresenceController::handleUpdatePresence(const StringHttpRequest &req) {
  StringHttpResponse resp;
  try {
    int64_t userId = std::stoll(req.getParam("auth_user_id", "0"));
    std::string username = req.getParam("auth_username", "");
    if (userId <= 0) {
      resp.setStatus(401);
      resp.setJsonContent(R"({"success":false,"error":"Unauthorized"})");
      return resp;
    }
    std::string state = "active";
    std::string activity = "portal";
    if (!req.getBodyString().empty()) {
      auto body = nlohmann::json::parse(req.getBodyString());
      state = body.value("state", std::string("active"));
      activity = body.value("activity", std::string("portal"));
    }
    if (state != "active" && state != "hidden" && state != "offline") {
      state = "active";
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (state == "offline") {
      users_.erase(userId);
    } else {
      auto &info = users_[userId];
      info.userId = userId;
      info.username = username;
      info.state = state;
      info.activity = activity;
      info.lastSeen = std::chrono::steady_clock::now();
    }
    resp.setStatus(200);
    resp.setJsonContent(R"({"success":true})");
    return resp;
  } catch (...) {
    resp.setStatus(400);
    resp.setJsonContent(R"({"success":false,"error":"Invalid JSON payload"})");
    return resp;
  }
}

StringHttpResponse
PresenceController::handleGetOnlineUsers(const StringHttpRequest &req) {
  (void)req;
  StringHttpResponse resp;
  nlohmann::json list = nlohmann::json::array();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    cleanupStaleUsers();
    auto now = std::chrono::steady_clock::now();
    for (const auto &[id, info] : users_) {
      auto idleSec =
          std::chrono::duration_cast<std::chrono::seconds>(now - info.lastSeen)
              .count();
      list.push_back({{"user_id", info.userId},
                      {"username", info.username},
                      {"state", info.state},
                      {"activity", info.activity},
                      {"idle_seconds", idleSec}});
    }
  }
  nlohmann::json payload = {
      {"success", true}, {"data", {{"count", list.size()}, {"users", list}}}};
  resp.setStatus(200);
  resp.setJsonContent(payload.dump());
  return resp;
}

void PresenceController::cleanupStaleUsers() {
  auto now = std::chrono::steady_clock::now();
  for (auto it = users_.begin(); it != users_.end();) {
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                       now - it->second.lastSeen)
                       .count();
    if (elapsed > timeoutSeconds_) {
      it = users_.erase(it);
    } else {
      ++it;
    }
  }
}

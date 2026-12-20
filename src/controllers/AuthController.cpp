#include "controllers/AuthController.h"

AuthController::AuthController(
    std::shared_ptr<UserDatabase> userDb,
    std::shared_ptr<PresenceController> presenceController)
    : userDb_(std::move(userDb)),
      presenceController_(std::move(presenceController)) {}

void AuthController::registerRoutes(App &app) {
  auto userDb = userDb_;
  auto presence = presenceController_;
  app.auth().setAuthHandler(
      [userDb](const std::string &username,
               const std::string &password) -> AuthResult {
        return userDb->authenticateUser(username, password);
      });
  app.auth().setRegisterHandler(
      [userDb](const RegisterRequest &request) -> RegisterResult {
        return userDb->registerUser(request);
      });
  app.useMiddleware([&app, presence](StringHttpRequest &req,
                                     StringHttpResponse &resp) -> bool {
    std::string path = req.getPath();
    if (path.rfind("/api/", 0) == 0 && path.rfind("/api/auth/", 0) != 0) {
      std::string token = app.auth().extractToken(req);
      if (token.empty()) {
        token = req.getQuery("token", "");
      }
      std::string userId;
      std::string username;
      if (token.empty() ||
          !app.auth().validateSession(token, userId, username)) {
        resp.setStatus(401);
        resp.setJsonContent(R"({"success":false,"error":"Unauthorized"})");
        return false;
      }
      req.setParam("auth_user_id", userId);
      req.setParam("auth_username", username);
      if (presence && path != "/api/presence") {
        try {
          presence->touchUser(std::stoll(userId), username);
        } catch (...) {
        }
      }
    }
    return true;
  });
}

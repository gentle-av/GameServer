#include "controllers/AuthController.h"

AuthController::AuthController(std::shared_ptr<UserDatabase> userDb)
    : userDb_(std::move(userDb)) {}

void AuthController::registerRoutes(App &app) {
  auto userDb = userDb_;
  app.auth().setAuthHandler(
      [userDb](const std::string &username,
               const std::string &password) -> AuthResult {
        return userDb->authenticateUser(username, password);
      });
  app.auth().setRegisterHandler(
      [userDb](const RegisterRequest &request) -> RegisterResult {
        return userDb->registerUser(request);
      });
  app.useMiddleware(
      [&app](StringHttpRequest &req, StringHttpResponse &resp) -> bool {
        std::string path = req.getPath();
        if (path.rfind("/api/", 0) == 0 && path.rfind("/api/auth/", 0) != 0) {
          std::string token = app.auth().extractToken(req);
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
        }
        return true;
      });
}

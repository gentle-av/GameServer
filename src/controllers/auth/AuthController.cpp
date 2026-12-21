#include "controllers/auth/AuthController.h"
#include <utility>

AuthController::AuthController(std::shared_ptr<UserRepository> userRepo,
                               std::shared_ptr<PresenceController> presence)
    : userRepo(std::move(userRepo)), presence(std::move(presence)) {}

void AuthController::registerRoutes(App &app) {
  auto repo = userRepo;
  auto pres = presence;
  app.auth().setAuthHandler([repo](const std::string &username,
                                   const std::string &password) -> AuthResult {
    return repo->authenticateUser(username, password);
  });
  app.auth().setRegisterHandler(
      [repo](const RegisterRequest &request) -> RegisterResult {
        return repo->registerUser(request);
      });
  app.useMiddleware(
      [&app, pres](StringHttpRequest &req, StringHttpResponse &resp) -> bool {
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
          if (pres && path != "/api/presence") {
            try {
              pres->touchUser(std::stoll(userId), username);
            } catch (...) {
            }
          }
        }
        return true;
      });
}

#pragma once

#include "controllers/auth/PresenceController.h"
#include "db/auth/UserRepository.h"
#include <html-server/app/App.h>
#include <memory>

class AuthController {
public:
  AuthController(std::shared_ptr<UserRepository> userRepo,
                 std::shared_ptr<PresenceController> presence = nullptr);
  void registerRoutes(App &app);

private:
  std::shared_ptr<UserRepository> userRepo;
  std::shared_ptr<PresenceController> presence;
};

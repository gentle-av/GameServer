#pragma once

#include "../db/UserDatabase.h"
#include "PresenceController.h"
#include <html-server/app/App.h>
#include <memory>

class AuthController {
public:
  AuthController(
      std::shared_ptr<UserDatabase> userDb,
      std::shared_ptr<PresenceController> presenceController = nullptr);
  void registerRoutes(App &app);

private:
  std::shared_ptr<UserDatabase> userDb_;
  std::shared_ptr<PresenceController> presenceController_;
};

#pragma once

#include "db/UserDatabase.h"
#include <html-server/app/App.h>
#include <memory>

class AuthController {
public:
  explicit AuthController(std::shared_ptr<UserDatabase> userDb);
  void registerRoutes(App &app);

private:
  std::shared_ptr<UserDatabase> userDb_;
};

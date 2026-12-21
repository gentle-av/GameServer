#pragma once

#include "db/core/DatabaseConnection.h"
#include <html-server/auth/AuthResult.h>
#include <html-server/auth/RegisterRequest.h>
#include <html-server/auth/RegisterResult.h>
#include <memory>
#include <string>

class UserRepository {
public:
  explicit UserRepository(std::shared_ptr<DatabaseConnection> db);
  RegisterResult registerUser(const RegisterRequest &request);
  AuthResult authenticateUser(const std::string &username,
                              const std::string &password);
  bool userExists(const std::string &username);

private:
  std::shared_ptr<DatabaseConnection> db;
};

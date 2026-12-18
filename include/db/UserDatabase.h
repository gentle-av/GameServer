#pragma once

#include <html-server/auth/AuthResult.h>
#include <html-server/auth/RegisterRequest.h>
#include <html-server/auth/RegisterResult.h>
#include <mutex>
#include <sqlite3.h>
#include <string>

class UserDatabase {
public:
  explicit UserDatabase(const std::string &dbPath);
  ~UserDatabase();
  UserDatabase(const UserDatabase &) = delete;
  UserDatabase &operator=(const UserDatabase &) = delete;
  bool isOpen() const;
  RegisterResult registerUser(const RegisterRequest &request);
  AuthResult authenticateUser(const std::string &username,
                              const std::string &password);
  bool userExists(const std::string &username);

private:
  bool initSchema();
  std::string generateSalt() const;
  std::string hashPassword(const std::string &password,
                           const std::string &salt) const;
  sqlite3 *db_ = nullptr;
  mutable std::mutex mutex_;
};

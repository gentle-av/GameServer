#include "db/auth/UserRepository.h"
#include "db/auth/PasswordHasher.h"
#include "db/core/SqliteStatement.h"
#include <utility>

UserRepository::UserRepository(std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

bool UserRepository::userExists(const std::string &username) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return false;
  }
  SqliteStatement stmt(handle,
                       "SELECT 1 FROM users WHERE username = ? LIMIT 1;");
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, username);
  return stmt.step();
}

RegisterResult UserRepository::registerUser(const RegisterRequest &request) {
  if (request.username.empty() || request.password.empty()) {
    return RegisterResult::createFailure("Username and password required");
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return RegisterResult::createFailure("Database unavailable");
  }
  SqliteStatement checkStmt(handle,
                            "SELECT 1 FROM users WHERE username = ? LIMIT 1;");
  if (!checkStmt.isValid()) {
    return RegisterResult::createFailure("Database query error");
  }
  checkStmt.bind(1, request.username);
  if (checkStmt.step()) {
    return RegisterResult::createFailure("User already exists");
  }
  std::string salt = PasswordHasher::generateSalt();
  std::string passwordHash =
      PasswordHasher::hashPassword(request.password, salt);
  SqliteStatement insertStmt(handle, "INSERT INTO users (username, "
                                     "password_hash, salt) VALUES (?, ?, ?);");
  if (!insertStmt.isValid()) {
    return RegisterResult::createFailure(
        "Failed to prepare registration query");
  }
  insertStmt.bind(1, request.username);
  insertStmt.bind(2, passwordHash);
  insertStmt.bind(3, salt);
  if (insertStmt.stepResult() != SQLITE_DONE) {
    return RegisterResult::createFailure("Failed to save user");
  }
  int64_t newUserId = db->lastInsertRowId();
  RegisterResult result = RegisterResult::createSuccess(
      std::to_string(newUserId), "Registration successful");
  result.userData["username"] = request.username;
  return result;
}

AuthResult UserRepository::authenticateUser(const std::string &username,
                                            const std::string &password) {
  if (username.empty() || password.empty()) {
    return AuthResult::createFailure("Username and password required");
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    return AuthResult::createFailure("Database unavailable");
  }
  SqliteStatement stmt(
      handle,
      "SELECT id, password_hash, salt FROM users WHERE username = ? LIMIT 1;");
  if (!stmt.isValid()) {
    return AuthResult::createFailure("Database query error");
  }
  stmt.bind(1, username);
  if (!stmt.step()) {
    return AuthResult::createFailure("Invalid username or password");
  }
  int64_t id = stmt.getInt64(0);
  std::string storedHash = stmt.getText(1);
  std::string salt = stmt.getText(2);
  if (PasswordHasher::hashPassword(password, salt) != storedHash) {
    return AuthResult::createFailure("Invalid username or password");
  }
  return AuthResult::createSuccess(std::to_string(id), username);
}

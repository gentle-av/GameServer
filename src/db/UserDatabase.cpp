#include "db/UserDatabase.h"
#include "db/SqliteStatement.h"
#include <filesystem>
#include <iomanip>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sstream>

UserDatabase::UserDatabase(const std::string &dbPath) {
  std::filesystem::path path(dbPath);
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path());
  }
  if (sqlite3_open(dbPath.c_str(), &db_) == SQLITE_OK) {
    initSchema();
  } else if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

UserDatabase::~UserDatabase() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

bool UserDatabase::isOpen() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return db_ != nullptr;
}

bool UserDatabase::initSchema() {
  const char *sql = "CREATE TABLE IF NOT EXISTS users ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                    "username TEXT UNIQUE NOT NULL, "
                    "email TEXT, "
                    "password_hash TEXT NOT NULL, "
                    "salt TEXT NOT NULL, "
                    "created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
                    ");";
  char *errMsg = nullptr;
  int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errMsg);
  if (errMsg) {
    sqlite3_free(errMsg);
  }
  return rc == SQLITE_OK;
}

std::string UserDatabase::generateSalt() const {
  unsigned char buffer[16];
  RAND_bytes(buffer, sizeof(buffer));
  std::ostringstream ss;
  for (unsigned char byte : buffer) {
    ss << std::hex << std::setw(2) << std::setfill('0')
       << static_cast<int>(byte);
  }
  return ss.str();
}

std::string UserDatabase::hashPassword(const std::string &password,
                                       const std::string &salt) const {
  std::string input = salt + password;
  unsigned char hash[EVP_MAX_MD_SIZE];
  unsigned int length = 0;
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
  EVP_DigestUpdate(ctx, input.data(), input.size());
  EVP_DigestFinal_ex(ctx, hash, &length);
  EVP_MD_CTX_free(ctx);
  std::ostringstream ss;
  for (unsigned int i = 0; i < length; ++i) {
    ss << std::hex << std::setw(2) << std::setfill('0')
       << static_cast<int>(hash[i]);
  }
  return ss.str();
}

bool UserDatabase::userExists(const std::string &username) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return false;
  }
  SqliteStatement stmt(db_, "SELECT 1 FROM users WHERE username = ? LIMIT 1;");
  if (!stmt.isValid()) {
    return false;
  }
  stmt.bind(1, username);
  return stmt.step();
}

RegisterResult UserDatabase::registerUser(const RegisterRequest &request) {
  if (request.username.empty() || request.password.empty()) {
    return RegisterResult::createFailure("Username and password required");
  }
  if (request.password.length() < 4) {
    return RegisterResult::createFailure(
        "Password must be at least 4 characters");
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return RegisterResult::createFailure("Database unavailable");
  }
  SqliteStatement checkStmt(db_,
                            "SELECT 1 FROM users WHERE username = ? LIMIT 1;");
  if (!checkStmt.isValid()) {
    return RegisterResult::createFailure("Database query error");
  }
  checkStmt.bind(1, request.username);
  if (checkStmt.step()) {
    return RegisterResult::createFailure("User already exists");
  }
  std::string salt = generateSalt();
  std::string passwordHash = hashPassword(request.password, salt);
  SqliteStatement insertStmt(db_, "INSERT INTO users (username, email, "
                                  "password_hash, salt) VALUES (?, ?, ?, ?);");
  if (!insertStmt.isValid()) {
    return RegisterResult::createFailure(
        "Failed to prepare registration query");
  }
  insertStmt.bind(1, request.username);
  insertStmt.bind(2, request.email);
  insertStmt.bind(3, passwordHash);
  insertStmt.bind(4, salt);
  if (insertStmt.stepResult() != SQLITE_DONE) {
    return RegisterResult::createFailure("Failed to save user");
  }
  int64_t newUserId = sqlite3_last_insert_rowid(db_);
  RegisterResult result = RegisterResult::createSuccess(
      std::to_string(newUserId), "Registration successful");
  result.userData["username"] = request.username;
  if (!request.email.empty()) {
    result.userData["email"] = request.email;
  }
  return result;
}

AuthResult UserDatabase::authenticateUser(const std::string &username,
                                          const std::string &password) {
  if (username.empty() || password.empty()) {
    return AuthResult::createFailure("Username and password required");
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!db_) {
    return AuthResult::createFailure("Database unavailable");
  }
  SqliteStatement stmt(
      db_,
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
  if (hashPassword(password, salt) != storedHash) {
    return AuthResult::createFailure("Invalid username or password");
  }
  return AuthResult::createSuccess(std::to_string(id), username);
}

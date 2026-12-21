#pragma once

#include <mutex>
#include <sqlite3.h>
#include <string>

class DatabaseConnection {
public:
  explicit DatabaseConnection(const std::string &dbPath);
  ~DatabaseConnection();
  DatabaseConnection(const DatabaseConnection &) = delete;
  DatabaseConnection &operator=(const DatabaseConnection &) = delete;
  bool isOpen() const;
  sqlite3 *handle() const;
  std::unique_lock<std::mutex> lock() const;
  int64_t lastInsertRowId() const;

private:
  bool initSchema();
  void migrateSchema();
  void seedGames();
  sqlite3 *db = nullptr;
  mutable std::mutex mutex;
};

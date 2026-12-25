#pragma once

#include <cstdint>
#include <sqlite3.h>
#include <string>

class SqliteStatement {
public:
  SqliteStatement(sqlite3 *db, const std::string &sql);
  ~SqliteStatement();
  SqliteStatement(const SqliteStatement &) = delete;
  SqliteStatement &operator=(const SqliteStatement &) = delete;
  bool isValid() const;
  void bind(int index, const std::string &value);
  void bind(int index, int64_t value);
  void bind(int index, double value);
  bool step();
  int stepResult();
  int64_t getInt64(int col) const;
  double getDouble(int col) const;
  std::string getText(int col) const;

private:
  sqlite3_stmt *stmt = nullptr;
};

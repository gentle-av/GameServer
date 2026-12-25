#include "db/core/SqliteStatement.h"

SqliteStatement::SqliteStatement(sqlite3 *db, const std::string &sql) {
  if (db) {
    sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
  }
}

SqliteStatement::~SqliteStatement() {
  if (stmt) {
    sqlite3_finalize(stmt);
    stmt = nullptr;
  }
}

bool SqliteStatement::isValid() const { return stmt != nullptr; }

void SqliteStatement::bind(int index, const std::string &value) {
  if (stmt) {
    sqlite3_bind_text(stmt, index, value.c_str(), -1, SQLITE_TRANSIENT);
  }
}

void SqliteStatement::bind(int index, int64_t value) {
  if (stmt) {
    sqlite3_bind_int64(stmt, index, value);
  }
}

void SqliteStatement::bind(int index, double value) {
  if (stmt) {
    sqlite3_bind_double(stmt, index, value);
  }
}

bool SqliteStatement::step() {
  return stmt && sqlite3_step(stmt) == SQLITE_ROW;
}

int SqliteStatement::stepResult() {
  return stmt ? sqlite3_step(stmt) : SQLITE_ERROR;
}

int64_t SqliteStatement::getInt64(int col) const {
  return stmt ? sqlite3_column_int64(stmt, col) : 0;
}

double SqliteStatement::getDouble(int col) const {
  return stmt ? sqlite3_column_double(stmt, col) : 0.0;
}

std::string SqliteStatement::getText(int col) const {
  if (!stmt) {
    return "";
  }
  const unsigned char *text = sqlite3_column_text(stmt, col);
  return text ? reinterpret_cast<const char *>(text) : "";
}

#include "db/SqliteStatement.h"

SqliteStatement::SqliteStatement(sqlite3 *db, const std::string &sql) {
  if (db) {
    sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt_, nullptr);
  }
}

SqliteStatement::~SqliteStatement() {
  if (stmt_) {
    sqlite3_finalize(stmt_);
    stmt_ = nullptr;
  }
}

bool SqliteStatement::isValid() const { return stmt_ != nullptr; }

void SqliteStatement::bind(int index, const std::string &value) {
  if (stmt_) {
    sqlite3_bind_text(stmt_, index, value.c_str(), -1, SQLITE_TRANSIENT);
  }
}

void SqliteStatement::bind(int index, int64_t value) {
  if (stmt_) {
    sqlite3_bind_int64(stmt_, index, value);
  }
}

bool SqliteStatement::step() {
  return stmt_ && sqlite3_step(stmt_) == SQLITE_ROW;
}

int SqliteStatement::stepResult() {
  return stmt_ ? sqlite3_step(stmt_) : SQLITE_ERROR;
}

void SqliteStatement::reset() {
  if (stmt_) {
    sqlite3_reset(stmt_);
    sqlite3_clear_bindings(stmt_);
  }
}

int64_t SqliteStatement::getInt64(int col) const {
  return stmt_ ? sqlite3_column_int64(stmt_, col) : 0;
}

std::string SqliteStatement::getText(int col) const {
  if (!stmt_) {
    return "";
  }
  const unsigned char *text = sqlite3_column_text(stmt_, col);
  return text ? reinterpret_cast<const char *>(text) : "";
}

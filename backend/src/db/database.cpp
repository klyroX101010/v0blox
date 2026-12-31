#include "v0blox/db/database.hpp"

#include <filesystem>
#include <stdexcept>

namespace v0blox::db {

// RAII prepared statement.
class Database::Statement {
 public:
  Statement(sqlite3* db, const std::string& sql) : db_(db) {
    if (sqlite3_prepare_v2(db, sql.c_str(), static_cast<int>(sql.size()), &stmt_, nullptr) != SQLITE_OK) {
      throw std::runtime_error(std::string("sqlite prepare failed: ") + sqlite3_errmsg(db));
    }
  }
  ~Statement() {
    if (stmt_ != nullptr) sqlite3_finalize(stmt_);
  }
  Statement(const Statement&) = delete;
  Statement& operator=(const Statement&) = delete;

  void bind(const Params& params) {
    if (static_cast<int>(params.size()) != sqlite3_bind_parameter_count(stmt_)) {
      throw std::runtime_error("sqlite bind: parameter count mismatch");
    }
    for (std::size_t i = 0; i < params.size(); ++i) {
      const int idx = static_cast<int>(i) + 1;
      const Param& p = params[i];
      int rc = SQLITE_OK;
      if (std::holds_alternative<std::nullptr_t>(p)) {
        rc = sqlite3_bind_null(stmt_, idx);
      } else if (std::holds_alternative<std::int64_t>(p)) {
        rc = sqlite3_bind_int64(stmt_, idx, std::get<std::int64_t>(p));
      } else {
        const std::string& s = std::get<std::string>(p);
        // SQLITE_TRANSIENT makes SQLite copy the string, so temporaries are safe.
        rc = sqlite3_bind_text(stmt_, idx, s.c_str(), static_cast<int>(s.size()), SQLITE_TRANSIENT);
      }
      if (rc != SQLITE_OK) throw std::runtime_error(std::string("sqlite bind failed: ") + sqlite3_errmsg(db_));
    }
  }

  // Returns true when a row is available, false when done. Throws on error.
  bool step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throw std::runtime_error(std::string("sqlite step failed: ") + sqlite3_errmsg(db_));
  }

  sqlite3_stmt* get() const { return stmt_; }

 private:
  sqlite3* db_;
  sqlite3_stmt* stmt_ = nullptr;
};

bool Row::isNull(int column) const { return sqlite3_column_type(stmt_, column) == SQLITE_NULL; }

std::int64_t Row::int64(int column) const { return sqlite3_column_int64(stmt_, column); }

std::string Row::text(int column) const {
  const unsigned char* data = sqlite3_column_text(stmt_, column);
  const int size = sqlite3_column_bytes(stmt_, column);
  if (data == nullptr) return {};
  return std::string(reinterpret_cast<const char*>(data), static_cast<std::size_t>(size));
}

Database::Database(const std::string& path) : path_(path) {
  if (path != ":memory:") {
    // Make sure the directory for the database file exists (e.g. "data/v0blox.db").
    std::error_code dirEc;
    const std::filesystem::path parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, dirEc);
  }
  int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
  if (sqlite3_open_v2(path.c_str(), &db_, flags, nullptr) != SQLITE_OK) {
    std::string message = db_ != nullptr ? sqlite3_errmsg(db_) : "unknown error";
    if (db_ != nullptr) sqlite3_close(db_);
    db_ = nullptr;
    throw std::runtime_error("sqlite open failed for '" + path + "': " + message);
  }
  sqlite3_busy_timeout(db_, 5000);
  execUnlocked("PRAGMA foreign_keys = ON");
  if (path != ":memory:") {
    // WAL gives better read concurrency and durability for a file database.
    execUnlocked("PRAGMA journal_mode = WAL");
    execUnlocked("PRAGMA synchronous = NORMAL");
  }
}

Database::~Database() {
  std::unique_lock<std::recursive_mutex> lock(mutex_);
  if (db_ != nullptr) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

void Database::throwLastError(const std::string& context) {
  throw std::runtime_error("sqlite " + context + ": " + (db_ != nullptr ? sqlite3_errmsg(db_) : "no handle"));
}

void Database::execUnlocked(const std::string& sql) {
  char* errmsg = nullptr;
  int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errmsg);
  if (rc != SQLITE_OK) {
    std::string message = errmsg != nullptr ? errmsg : sqlite3_errmsg(db_);
    if (errmsg != nullptr) sqlite3_free(errmsg);
    throw std::runtime_error("sqlite exec failed: " + message);
  }
}

void Database::exec(const std::string& sql) {
  std::unique_lock<std::recursive_mutex> lock(mutex_);
  execUnlocked(sql);
}

std::int64_t Database::run(const std::string& sql, const Params& params) {
  std::unique_lock<std::recursive_mutex> lock(mutex_);
  Statement stmt(db_, sql);
  stmt.bind(params);
  while (stmt.step()) {
  }
  return sqlite3_changes(db_);
}

std::int64_t Database::insert(const std::string& sql, const Params& params) {
  std::unique_lock<std::recursive_mutex> lock(mutex_);
  Statement stmt(db_, sql);
  stmt.bind(params);
  while (stmt.step()) {
  }
  return sqlite3_last_insert_rowid(db_);
}

void Database::query(const std::string& sql, const Params& params, const std::function<void(const Row&)>& onRow) {
  std::unique_lock<std::recursive_mutex> lock(mutex_);
  Statement stmt(db_, sql);
  stmt.bind(params);
  Row row(stmt.get());
  while (stmt.step()) {
    onRow(row);
  }
}

}  // namespace v0blox::db

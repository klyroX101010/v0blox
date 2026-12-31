#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace v0blox::db {

using Param = std::variant<std::nullptr_t, std::int64_t, std::string>;
using Params = std::vector<Param>;

// Read-only view over the current result row. Only valid inside a Database::query callback.
class Row {
 public:
  explicit Row(sqlite3_stmt* stmt) : stmt_(stmt) {}
  bool isNull(int column) const;
  std::int64_t int64(int column) const;
  std::string text(int column) const;

 private:
  sqlite3_stmt* stmt_;
};

// Thread-safe wrapper around a single SQLite connection.
// All SQL uses prepared statements with bound parameters (no string interpolation).
class Database {
 public:
  // path: file path, or ":memory:" for an in-memory database (tests).
  explicit Database(const std::string& path);
  ~Database();

  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  const std::string& path() const { return path_; }

  // Executes one or more statements without parameters (DDL, PRAGMAs).
  void exec(const std::string& sql);

  // Executes a single statement. Returns the number of changed rows.
  std::int64_t run(const std::string& sql, const Params& params = {});

  // Executes an INSERT. Returns the new row id.
  std::int64_t insert(const std::string& sql, const Params& params = {});

  // Executes a query and invokes onRow for each result row.
  void query(const std::string& sql, const Params& params, const std::function<void(const Row&)>& onRow);

  // Runs fn inside a transaction (BEGIN IMMEDIATE / COMMIT). Nested calls use savepoints.
  // Rolls back and rethrows when fn throws.
  template <typename Fn>
  auto transaction(Fn&& fn) -> decltype(fn()) {
    std::unique_lock<std::recursive_mutex> lock(mutex_);
    const bool outer = txDepth_ == 0;
    const std::string savepoint = "v0_sp_" + std::to_string(txDepth_);
    if (outer) {
      execUnlocked("BEGIN IMMEDIATE");
    } else {
      execUnlocked("SAVEPOINT " + savepoint);
    }
    ++txDepth_;
    try {
      if constexpr (std::is_void_v<decltype(fn())>) {
        fn();
        --txDepth_;
        if (outer) {
          execUnlocked("COMMIT");
        } else {
          execUnlocked("RELEASE " + savepoint);
        }
      } else {
        auto result = fn();
        --txDepth_;
        if (outer) {
          execUnlocked("COMMIT");
        } else {
          execUnlocked("RELEASE " + savepoint);
        }
        return result;
      }
    } catch (...) {
      --txDepth_;
      try {
        if (outer) {
          execUnlocked("ROLLBACK");
        } else {
          execUnlocked("ROLLBACK TO " + savepoint);
          execUnlocked("RELEASE " + savepoint);
        }
      } catch (...) {
        // Rollback failure must not hide the original error.
      }
      throw;
    }
  }

 private:
  sqlite3* handle() const { return db_; }
  class Statement;
  void execUnlocked(const std::string& sql);
  [[noreturn]] void throwLastError(const std::string& context);

  sqlite3* db_ = nullptr;
  std::string path_;
  mutable std::recursive_mutex mutex_;
  int txDepth_ = 0;
};

}  // namespace v0blox::db

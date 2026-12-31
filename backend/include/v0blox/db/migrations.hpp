#pragma once

#include <string>
#include <vector>

#include "v0blox/db/database.hpp"

namespace v0blox::db {

struct Migration {
  int version;
  std::string name;
  std::string sql;
};

// Migrations compiled into the binary from db/migrations/*.sql (sorted by version).
const std::vector<Migration>& embeddedMigrations();

// Applies all pending migrations inside transactions and records them in schema_migrations.
// Returns the number of migrations applied.
int runMigrations(Database& db);

}  // namespace v0blox::db

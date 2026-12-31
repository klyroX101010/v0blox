#include "v0blox/db/migrations.hpp"

#include <set>
#include <stdexcept>

#include "v0blox/core/logger.hpp"
#include "v0blox/core/util.hpp"

namespace v0blox::db {

int runMigrations(Database& db) {
  db.exec(
      "CREATE TABLE IF NOT EXISTS schema_migrations ("
      "  version    INTEGER PRIMARY KEY,"
      "  name       TEXT NOT NULL,"
      "  applied_at TEXT NOT NULL"
      ")");

  std::set<int> applied;
  db.query("SELECT version FROM schema_migrations", {}, [&](const Row& row) { applied.insert(static_cast<int>(row.int64(0))); });

  int count = 0;
  for (const Migration& m : embeddedMigrations()) {
    if (applied.count(m.version) != 0) continue;
    const std::string now = util::formatIso8601(util::nowUnixSeconds());
    db.transaction([&] {
      db.exec(m.sql);
      db.run("INSERT INTO schema_migrations (version, name, applied_at) VALUES (?, ?, ?)",
             {static_cast<std::int64_t>(m.version), m.name, now});
    });
    Logger::info("applied database migration", {{"version", std::to_string(m.version)}, {"name", m.name}});
    ++count;
  }
  return count;
}

}  // namespace v0blox::db

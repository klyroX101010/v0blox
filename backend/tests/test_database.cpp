#include <doctest/doctest.h>

#include <stdexcept>

#include "test_helpers.hpp"
#include "v0blox/audit/audit_log.hpp"
#include "v0blox/auth/session_repository.hpp"
#include "v0blox/core/error.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/db/database.hpp"
#include "v0blox/db/migrations.hpp"
#include "v0blox/users/user_repository.hpp"

using namespace v0blox;

namespace {
bool tableExists(db::Database& database, const std::string& name) {
  bool exists = false;
  database.query("SELECT name FROM sqlite_master WHERE type = 'table' AND name = ?", {name},
                 [&](const db::Row&) { exists = true; });
  return exists;
}
}  // namespace

TEST_SUITE("database and migrations") {
  TEST_CASE("migrations create the schema and are idempotent") {
    db::Database database(":memory:");
    const int applied = db::runMigrations(database);
    CHECK(applied == static_cast<int>(db::embeddedMigrations().size()));
    CHECK(applied >= 1);
    CHECK(tableExists(database, "users"));
    CHECK(tableExists(database, "sessions"));
    CHECK(tableExists(database, "audit_log"));
    CHECK(tableExists(database, "schema_migrations"));

    CHECK(db::runMigrations(database) == 0);
  }

  TEST_CASE("transactions roll back on error") {
    db::Database database(":memory:");
    db::runMigrations(database);
    CHECK_THROWS_AS(
        database.transaction([&] {
          database.insert("INSERT INTO audit_log (action, created_at) VALUES ('a', 'now')");
          throw std::runtime_error("abort");
        }),
        std::runtime_error);
    std::int64_t count = -1;
    database.query("SELECT COUNT(*) FROM audit_log", {}, [&](const db::Row& row) { count = row.int64(0); });
    CHECK(count == 0);
  }

  TEST_CASE("nested transactions use savepoints") {
    db::Database database(":memory:");
    db::runMigrations(database);
    database.transaction([&] {
      database.insert("INSERT INTO audit_log (action, created_at) VALUES ('outer', 'now')");
      CHECK_THROWS_AS(
          database.transaction([&] {
            database.insert("INSERT INTO audit_log (action, created_at) VALUES ('inner', 'now')");
            throw std::runtime_error("abort inner");
          }),
          std::runtime_error);
    });
    std::int64_t count = 0;
    database.query("SELECT COUNT(*) FROM audit_log WHERE action = 'outer'", {}, [&](const db::Row& r) { count = r.int64(0); });
    CHECK(count == 1);
    database.query("SELECT COUNT(*) FROM audit_log WHERE action = 'inner'", {}, [&](const db::Row& r) { count = r.int64(0); });
    CHECK(count == 0);
  }

  TEST_CASE("prepared statements neutralise SQL injection attempts") {
    db::Database database(":memory:");
    db::runMigrations(database);
    const std::string evil = "x'); DROP TABLE users; --";
    database.insert("INSERT INTO audit_log (action, created_at) VALUES (?, 'now')", {evil});
    CHECK(tableExists(database, "users"));
    bool found = false;
    database.query("SELECT action FROM audit_log WHERE action = ?", {evil}, [&](const db::Row& r) {
      found = r.text(0) == evil;
    });
    CHECK(found);
  }
}

TEST_SUITE("repositories") {
  struct Fixture {
    db::Database database{":memory:"};
    UserRepository users{database};
    SessionRepository sessions{database};
    AuditLog audit{database};
    Fixture() { db::runMigrations(database); }
    std::int64_t makeUser(const std::string& username, const std::string& email) {
      return users.create(NewUser{username, email, username, "hash:" + username, "member"});
    }
  };

  TEST_CASE("user create and lookups are case-insensitive") {
    Fixture f;
    const std::int64_t id = f.makeUser("Alice", "Alice@Example.com");
    CHECK(id > 0);
    auto byName = f.users.findByUsername("aLiCe");
    REQUIRE(byName.has_value());
    CHECK(byName->email == "Alice@Example.com");
    CHECK(byName->displayName == "Alice");
    CHECK(byName->role == "member");
    CHECK(byName->status == "active");
    CHECK(byName->avatarColor == "#6366F1");
    CHECK(f.users.findByEmail("alice@example.COM").has_value());
    CHECK(f.users.findById(id).has_value());
    CHECK_FALSE(f.users.findById(id + 1).has_value());
  }

  TEST_CASE("duplicate username and email are rejected with conflict") {
    Fixture f;
    f.makeUser("Alice", "alice@example.com");
    try {
      f.makeUser("alice", "other@example.com");
      FAIL("expected conflict");
    } catch (const ApiError& e) {
      CHECK(e.status() == 409);
      CHECK(e.code() == "username_taken");
    }
    try {
      f.makeUser("Bob", "ALICE@example.com");
      FAIL("expected conflict");
    } catch (const ApiError& e) {
      CHECK(e.status() == 409);
      CHECK(e.code() == "email_taken");
    }
    std::int64_t count = 0;
    f.database.query("SELECT COUNT(*) FROM users", {}, [&](const db::Row& r) { count = r.int64(0); });
    CHECK(count == 1);
  }

  TEST_CASE("profile update persists") {
    Fixture f;
    const std::int64_t id = f.makeUser("carol", "carol@example.com");
    f.users.updateProfile(id, "Carol C", "Builder of worlds", "#FF5500", util::formatIso8601(util::nowUnixSeconds()));
    auto user = f.users.findById(id);
    REQUIRE(user.has_value());
    CHECK(user->displayName == "Carol C");
    CHECK(user->bio == "Builder of worlds");
    CHECK(user->avatarColor == "#FF5500");
  }

  TEST_CASE("sessions: create, find, touch, remove") {
    Fixture f;
    const std::int64_t id = f.makeUser("dave", "dave@example.com");
    const std::int64_t now = util::nowUnixSeconds();
    f.sessions.create(id, "hash-1", now + 3600, "127.0.0.1", "unit-test");
    auto session = f.sessions.findByTokenHash("hash-1");
    REQUIRE(session.has_value());
    CHECK(session->userId == id);
    CHECK(session->expiresAt == util::formatIso8601(now + 3600));

    f.sessions.touch(session->id, now + 5);
    session = f.sessions.findByTokenHash("hash-1");
    CHECK(session->lastSeenAt == util::formatIso8601(now + 5));

    // An expired session is removed by removeExpired; a live one stays.
    f.sessions.create(id, "hash-expired", now - 1, "", "");
    CHECK(f.sessions.removeExpired(now) == 1);
    CHECK_FALSE(f.sessions.findByTokenHash("hash-expired").has_value());
    CHECK(f.sessions.findByTokenHash("hash-1").has_value());

    CHECK(f.sessions.removeAllForUser(id) == 1);
    CHECK_FALSE(f.sessions.findByTokenHash("hash-1").has_value());
  }

  TEST_CASE("audit log records entries") {
    Fixture f;
    const std::int64_t id = f.makeUser("erin", "erin@example.com");
    f.audit.record(id, "user.login", "erin", "127.0.0.1", {{"method", "password"}});
    f.audit.record(std::nullopt, "user.login_failed", "nobody", "127.0.0.1");
    std::int64_t count = 0;
    f.database.query("SELECT COUNT(*) FROM audit_log WHERE action = 'user.login' AND actor_user_id = ?", {id},
                     [&](const db::Row& r) { count = r.int64(0); });
    CHECK(count == 1);
    f.database.query("SELECT COUNT(*) FROM audit_log WHERE actor_user_id IS NULL", {}, [&](const db::Row& r) {
      count = r.int64(0);
    });
    CHECK(count == 1);
  }
}

#include <doctest/doctest.h>

#include "v0blox/audit/audit_log.hpp"
#include "v0blox/auth/auth_service.hpp"
#include "v0blox/auth/session_repository.hpp"
#include "v0blox/core/error.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/db/migrations.hpp"
#include "v0blox/users/user_repository.hpp"
#include "v0blox/users/user_service.hpp"

using namespace v0blox;

namespace {

struct AuthFixture {
  db::Database database{":memory:"};
  UserRepository users{database};
  SessionRepository sessions{database};
  AuditLog audit{database};
  PasswordHasher hasher{PasswordHasher::Params{1024, 1, 1, 32, 16}};
  AuthService auth{database, users, sessions, audit, hasher, 3600, 300};
  UserService userService{database, users, audit};

  AuthFixture() { db::runMigrations(database); }

  static nlohmann::json registerBody(const std::string& username, const std::string& email,
                                     const std::string& password = "Sup3rSecret!") {
    return {{"username", username}, {"email", email}, {"password", password}, {"displayName", "Player " + username}};
  }

  std::int64_t auditCount(const std::string& action) {
    std::int64_t count = 0;
    database.query("SELECT COUNT(*) FROM audit_log WHERE action = ?", {action},
                   [&](const db::Row& r) { count = r.int64(0); });
    return count;
  }
};

}  // namespace

TEST_SUITE("auth service") {
  TEST_CASE("register creates a user, a session and audit records") {
    AuthFixture f;
    const AuthResult result = f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "10.0.0.1", "unit-test");
    CHECK(result.user.username == "alice");
    CHECK(result.user.displayName == "Player alice");
    CHECK(result.user.role == "member");
    CHECK(result.token.size() >= 40);
    CHECK(result.expiresAtUnix > util::nowUnixSeconds());

    auto stored = f.users.findByUsername("alice");
    REQUIRE(stored.has_value());
    CHECK(stored->email == "alice@example.com");
    CHECK(stored->passwordHash != "Sup3rSecret!");
    CHECK(stored->passwordHash.rfind("$argon2id$", 0) == 0);
    CHECK(f.hasher.verify("Sup3rSecret!", stored->passwordHash));
    CHECK(result.user.toJson().dump().find("alice@example.com") == std::string::npos);  // email is private
    CHECK(result.user.toJson().dump().find(stored->passwordHash) == std::string::npos);

    // The session is stored hashed, never as the raw token.
    auto session = f.sessions.findByTokenHash(util::blake2b256Hex(result.token));
    REQUIRE(session.has_value());
    CHECK(session->userId == stored->id);
    CHECK_FALSE(f.sessions.findByTokenHash(result.token).has_value());
    CHECK(f.auditCount("user.registered") == 1);
  }

  TEST_CASE("register validates input and reports per-field errors") {
    AuthFixture f;
    nlohmann::json body = {{"username", "a"}, {"email", "nope"}, {"password", "short"}};
    try {
      f.auth.registerAccount(body, "ip", "ua");
      FAIL("expected validation error");
    } catch (const ApiError& e) {
      CHECK(e.status() == 422);
      CHECK(e.code() == "validation_failed");
      CHECK(e.fields().contains("username"));
      CHECK(e.fields().contains("email"));
      CHECK(e.fields().contains("password"));
      CHECK_FALSE(e.fields().contains("displayName"));
    }

    try {
      f.auth.registerAccount(nlohmann::json{{"username", "bob"}}, "ip", "ua");
      FAIL("expected validation error");
    } catch (const ApiError& e) {
      CHECK(e.status() == 422);
      CHECK(e.fields().contains("email"));
      CHECK(e.fields().contains("password"));
      CHECK(e.fields()["email"] == "This field is required.");
    }

    try {
      f.auth.registerAccount(nlohmann::json::array(), "ip", "ua");
      FAIL("expected bad request");
    } catch (const ApiError& e) {
      CHECK(e.status() == 400);
      CHECK(e.code() == "invalid_body");
    }

    // Nothing was created.
    CHECK_FALSE(f.users.findByUsername("bob").has_value());
  }

  TEST_CASE("register defaults the display name to the username") {
    AuthFixture f;
    nlohmann::json body = {{"username", "noDisplay"}, {"email", "nodisplay@example.com"}, {"password", "Sup3rSecret!"}};
    const AuthResult result = f.auth.registerAccount(body, "ip", "ua");
    CHECK(result.user.displayName == "noDisplay");
  }

  TEST_CASE("duplicate username and email are rejected case-insensitively") {
    AuthFixture f;
    f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");
    try {
      f.auth.registerAccount(AuthFixture::registerBody("ALICE", "other@example.com"), "ip", "ua");
      FAIL("expected conflict");
    } catch (const ApiError& e) {
      CHECK(e.status() == 409);
      CHECK(e.code() == "username_taken");
    }
    try {
      f.auth.registerAccount(AuthFixture::registerBody("alice2", "Alice@Example.com"), "ip", "ua");
      FAIL("expected conflict");
    } catch (const ApiError& e) {
      CHECK(e.status() == 409);
      CHECK(e.code() == "email_taken");
    }
    CHECK(f.auditCount("user.registered") == 1);
  }

  TEST_CASE("login works with username or email and returns a session") {
    AuthFixture f;
    f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");

    const AuthResult byName = f.auth.login({{"login", "aLiCe"}, {"password", "Sup3rSecret!"}}, "ip", "ua");
    CHECK(byName.user.username == "alice");
    auto ctx = f.auth.authenticate(byName.token);
    REQUIRE(ctx.has_value());
    CHECK(ctx->user.username == "alice");
    CHECK(ctx->user.email == "alice@example.com");

    const AuthResult byEmail = f.auth.login({{"login", " ALICE@example.com "}, {"password", "Sup3rSecret!"}}, "ip", "ua");
    CHECK(byEmail.user.username == "alice");
    CHECK(byEmail.token != byName.token);
    CHECK(f.auditCount("user.login") == 2);
  }

  TEST_CASE("wrong credentials fail with the same error") {
    AuthFixture f;
    f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");

    auto expectInvalid = [&](const nlohmann::json& body) {
      try {
        f.auth.login(body, "ip", "ua");
        FAIL("expected 401");
      } catch (const ApiError& e) {
        CHECK(e.status() == 401);
        CHECK(e.code() == "invalid_credentials");
      }
    };
    expectInvalid({{"login", "alice"}, {"password", "wrong-password"}});
    expectInvalid({{"login", "nobody"}, {"password", "Sup3rSecret!"}});

    try {
      f.auth.login({{"login", "alice"}}, "ip", "ua");
      FAIL("expected 422");
    } catch (const ApiError& e) {
      CHECK(e.status() == 422);
      CHECK(e.fields().contains("password"));
    }
    CHECK(f.auditCount("user.login_failed") == 2);
    CHECK(f.auditCount("user.login") == 0);
  }

  TEST_CASE("banned accounts can not sign in and existing sessions stop working") {
    AuthFixture f;
    const AuthResult result = f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");
    f.database.run("UPDATE users SET status = 'banned' WHERE username = ?", {"alice"});

    CHECK_FALSE(f.auth.authenticate(result.token).has_value());
    try {
      f.auth.login({{"login", "alice"}, {"password", "Sup3rSecret!"}}, "ip", "ua");
      FAIL("expected 403");
    } catch (const ApiError& e) {
      CHECK(e.status() == 403);
      CHECK(e.code() == "account_disabled");
    }
  }

  TEST_CASE("logout revokes only the given session") {
    AuthFixture f;
    const AuthResult first = f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");
    const AuthResult second = f.auth.login({{"login", "alice"}, {"password", "Sup3rSecret!"}}, "ip", "ua");

    f.auth.logout(first.token, "ip");
    CHECK_FALSE(f.auth.authenticate(first.token).has_value());
    CHECK(f.auth.authenticate(second.token).has_value());

    // Unknown or empty tokens are ignored.
    CHECK_NOTHROW(f.auth.logout("not-a-real-token", "ip"));
    CHECK_NOTHROW(f.auth.logout("", "ip"));
    CHECK(f.auditCount("user.logout") == 1);
  }

  TEST_CASE("expired sessions are rejected and deleted") {
    AuthFixture f;
    const AuthResult result = f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");
    CHECK(f.auth.authenticate(result.token).has_value());

    // Force the session to be expired.
    f.database.run("UPDATE sessions SET expires_at = ?", {util::formatIso8601(util::nowUnixSeconds() - 10)});
    CHECK_FALSE(f.auth.authenticate(result.token).has_value());
    CHECK_FALSE(f.sessions.findByTokenHash(util::blake2b256Hex(result.token)).has_value());
    CHECK_FALSE(f.auth.authenticate("").has_value());
    CHECK_FALSE(f.auth.authenticate("random-token").has_value());
  }

  TEST_CASE("profile updates are validated, persisted and audited") {
    AuthFixture f;
    const AuthResult result = f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");
    const std::int64_t userId = result.user.id;

    PublicUser updated = f.userService.updateOwnProfile(userId, {{"displayName", "  Alice A  "}, {"bio", "I build worlds."}, {"avatarColor", "#ff5500"}}, "ip");
    CHECK(updated.displayName == "Alice A");
    CHECK(updated.bio == "I build worlds.");
    CHECK(updated.avatarColor == "#FF5500");
    CHECK(f.users.findById(userId)->displayName == "Alice A");
    CHECK(f.auditCount("user.profile_updated") == 1);

    // Partial update keeps other fields.
    PublicUser partial = f.userService.updateOwnProfile(userId, {{"bio", "New bio"}}, "ip");
    CHECK(partial.displayName == "Alice A");
    CHECK(partial.bio == "New bio");

    try {
      f.userService.updateOwnProfile(userId, {{"isAdmin", true}}, "ip");
      FAIL("expected 422");
    } catch (const ApiError& e) {
      CHECK(e.status() == 422);
      CHECK(e.fields().contains("isAdmin"));
    }
    try {
      f.userService.updateOwnProfile(userId, {{"avatarColor", "red"}}, "ip");
      FAIL("expected 422");
    } catch (const ApiError& e) {
      CHECK(e.fields().contains("avatarColor"));
    }
    try {
      f.userService.updateOwnProfile(userId + 999, {{"bio", "x"}}, "ip");
      FAIL("expected 404");
    } catch (const ApiError& e) {
      CHECK(e.status() == 404);
    }
  }

  TEST_CASE("public profile lookup is case-insensitive and hides private data") {
    AuthFixture f;
    f.auth.registerAccount(AuthFixture::registerBody("alice", "alice@example.com"), "ip", "ua");
    PublicUser profile = f.userService.getByUsername("ALICE");
    CHECK(profile.username == "alice");
    const std::string json = profile.toJson().dump();
    CHECK(json.find("email") == std::string::npos);
    CHECK(json.find("password") == std::string::npos);
    CHECK_THROWS_AS(f.userService.getByUsername("ghost"), ApiError);
  }
}

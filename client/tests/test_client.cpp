#include <doctest/doctest.h>

#include <memory>
#include <string>

#include "test_helpers.hpp"
#include "v0blox/app/app.hpp"
#include "v0blox/client/api_client.hpp"
#include "v0blox/http/http_server.hpp"

using namespace v0blox;
using v0blox::client::ApiClient;

namespace {

// Starts the real backend on an ephemeral port; the client talks to it over TCP.
struct ClientFixture {
  v0test::TempDir dir{"client"};
  Config config;
  std::unique_ptr<App> app;
  std::unique_ptr<http::HttpServer> server;
  std::unique_ptr<ApiClient> client;

  explicit ClientFixture(const std::string& label) {
    config = v0test::testConfig(dir.child(label + ".db"));
    app = std::make_unique<App>(config);
    server = std::make_unique<http::HttpServer>(config, [this](const http::HttpRequest& request) {
      return app->handle(request);
    });
    server->start();
    client = std::make_unique<ApiClient>("http://127.0.0.1:" + std::to_string(server->port()));
  }

  std::string baseUrl() const { return "http://127.0.0.1:" + std::to_string(server->port()); }
};

}  // namespace

TEST_SUITE("c++ api client") {
  TEST_CASE("base URLs are validated") {
    CHECK(ApiClient::isValidBaseUrl("http://127.0.0.1:8080"));
    CHECK(ApiClient::isValidBaseUrl("http://localhost:8080"));
    CHECK(ApiClient::isValidBaseUrl("http://v0blox.local"));
    CHECK(ApiClient::isValidBaseUrl("http://192.168.1.20:9000/"));
    CHECK_FALSE(ApiClient::isValidBaseUrl(""));
    CHECK_FALSE(ApiClient::isValidBaseUrl("https://example.com"));
    CHECK_FALSE(ApiClient::isValidBaseUrl("127.0.0.1:8080"));
    CHECK_FALSE(ApiClient::isValidBaseUrl("http://"));
    CHECK_FALSE(ApiClient::isValidBaseUrl("http://host:notaport"));
    CHECK_FALSE(ApiClient::isValidBaseUrl("http://host:99999"));
    CHECK_FALSE(ApiClient::isValidBaseUrl("http://bad host:8080"));
  }

  TEST_CASE("register, session, profile update, logout and login against the real server") {
    ClientFixture f("flow");

    // Register
    client::Session session = f.client->registerAccount("nova", "nova@example.com", "Sup3rSecret!", "Nova Player");
    CHECK(f.client->signedIn());
    CHECK(f.client->token().size() >= 40);
    CHECK(session.user.username == "nova");
    CHECK(session.user.displayName == "Nova Player");
    CHECK(session.user.role == "member");
    CHECK(session.user.avatarColor == "#6366F1");
    CHECK_FALSE(session.expiresAt.empty());

    // The bearer token authenticates follow-up calls.
    client::Session fetched = f.client->fetchSession();
    CHECK(fetched.user.id == session.user.id);
    CHECK(fetched.user.username == "nova");
    CHECK(f.client->getMe().username == "nova");

    // Profile update (only the given fields are sent).
    client::User updated = f.client->updateProfile("Nova Prime", "I build worlds.", "#22c55e");
    CHECK(updated.displayName == "Nova Prime");
    CHECK(updated.bio == "I build worlds.");
    CHECK(updated.avatarColor == "#22C55E");

    client::User partial = f.client->updateProfile(std::nullopt, "New bio", std::nullopt);
    CHECK(partial.displayName == "Nova Prime");
    CHECK(partial.bio == "New bio");
    CHECK(partial.avatarColor == "#22C55E");

    // Public profile sees the same data.
    client::User publicUser = f.client->publicProfile("NOVA");
    CHECK(publicUser.username == "nova");
    CHECK(publicUser.bio == "New bio");

    // Logout revokes the token.
    f.client->logout();
    CHECK_FALSE(f.client->signedIn());
    try {
      f.client->fetchSession();
      FAIL("expected 401 after logout");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 401);
      CHECK(e.code() == "unauthenticated");
    }

    // Wrong password vs right password.
    try {
      f.client->login("nova", "wrong-password");
      FAIL("expected 401");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 401);
      CHECK(e.code() == "invalid_credentials");
      CHECK_FALSE(f.client->signedIn());
    }
    client::Session second = f.client->login("NOVA@example.com", "Sup3rSecret!");
    CHECK(f.client->signedIn());
    CHECK(second.user.username == "nova");
    CHECK(f.client->getMe().displayName == "Nova Prime");
  }

  TEST_CASE("server validation errors carry field messages") {
    ClientFixture f("errors");

    try {
      f.client->registerAccount("x", "not-an-email", "short", "");
      FAIL("expected 422");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 422);
      CHECK(e.code() == "validation_failed");
      CHECK(e.fields().count("username") == 1);
      CHECK(e.fields().count("email") == 1);
      CHECK(e.fields().count("password") == 1);
      CHECK_FALSE(f.client->signedIn());
    }

    f.client->registerAccount("taken", "taken@example.com", "Sup3rSecret!", "");
    f.client->logout();
    try {
      f.client->registerAccount("TAKEN", "other@example.com", "Sup3rSecret!", "");
      FAIL("expected 409");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 409);
      CHECK(e.code() == "username_taken");
      CHECK(e.fields().count("username") == 1);
    }

    try {
      f.client->publicProfile("nobody-here");
      FAIL("expected 404");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 404);
      CHECK(e.code() == "not_found");
    }

    // Calls that need a session fail with 401 and leave the client signed out.
    try {
      f.client->getMe();
      FAIL("expected 401");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 401);
    }
    try {
      f.client->updateProfile("X", std::nullopt, std::nullopt);
      FAIL("expected 401");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 401);
    }
  }

  TEST_CASE("unreachable and invalid servers give a network error") {
    ApiClient unreachable("http://127.0.0.1:1");
    try {
      unreachable.login("nova", "Sup3rSecret!");
      FAIL("expected network error");
    } catch (const ApiClient::Error& e) {
      CHECK(e.status() == 0);
      CHECK(e.code() == "network_error");
      CHECK(std::string(e.what()).find("127.0.0.1:1") != std::string::npos);
    }

    ApiClient invalid("ftp://nope");
    try {
      invalid.login("nova", "Sup3rSecret!");
      FAIL("expected invalid_url");
    } catch (const ApiClient::Error& e) {
      CHECK(e.code() == "invalid_url");
    }

    // logout() never throws, even with an unreachable server.
    ApiClient offline("http://127.0.0.1:1");
    CHECK_NOTHROW(offline.logout());
  }
}

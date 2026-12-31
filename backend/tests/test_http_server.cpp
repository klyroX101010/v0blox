#include <doctest/doctest.h>

#include <asio.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "test_helpers.hpp"
#include "v0blox/app/app.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/http/http_server.hpp"

using namespace v0blox;

namespace {

struct TestResponse {
  int status = 0;
  std::vector<std::pair<std::string, std::string>> headers;  // names lowercased
  std::vector<std::string> setCookies;
  std::string body;

  std::string header(const std::string& name) const {
    for (const auto& [key, value] : headers) {
      if (key == name) return value;
    }
    return {};
  }
  // Extracts "<name>=<value>" from Set-Cookie, e.g. "v0_session".
  std::string cookieValue(const std::string& name) const {
    for (const std::string& cookie : setCookies) {
      const auto prefix = name + "=";
      if (cookie.rfind(prefix, 0) == 0) {
        const auto end = cookie.find(';', prefix.size());
        return cookie.substr(prefix.size(), end == std::string::npos ? std::string::npos : end - prefix.size());
      }
    }
    return {};
  }
  nlohmann::json json() const { return nlohmann::json::parse(body); }
};

// Minimal synchronous HTTP/1.1 client for tests.
class TestClient {
 public:
  explicit TestClient(std::uint16_t port) : port_(port) {}

  TestResponse request(const std::string& method, const std::string& path, const std::string& body = "",
                       const std::vector<std::pair<std::string, std::string>>& headers = {}, bool keepAlive = false) {
    if (!connected_) {
      socket_ = asio::ip::tcp::socket(io_);
      socket_.connect(asio::ip::tcp::endpoint(asio::ip::make_address("127.0.0.1"), port_));
      connected_ = true;
    }
    std::ostringstream raw;
    raw << method << ' ' << path << " HTTP/1.1\r\n";
    raw << "Host: 127.0.0.1:" << port_ << "\r\n";
    bool hasContentType = false;
    for (const auto& [name, value] : headers) {
      if (util::toLower(name) == "content-type") hasContentType = true;
      raw << name << ": " << value << "\r\n";
    }
    if (!hasContentType && !body.empty()) raw << "Content-Type: application/json\r\n";
    if (!body.empty() || method == "POST" || method == "PATCH" || method == "PUT") {
      raw << "Content-Length: " << body.size() << "\r\n";
    }
    raw << "Connection: " << (keepAlive ? "keep-alive" : "close") << "\r\n\r\n";
    raw << body;
    const std::string payload = raw.str();
    asio::write(socket_, asio::buffer(payload));

    TestResponse response = readResponse(method != "HEAD");
    if (!keepAlive) close();
    return response;
  }

  void close() {
    if (connected_) {
      std::error_code ec;
      socket_.shutdown(asio::ip::tcp::socket::shutdown_both, ec);
      socket_.close(ec);
      connected_ = false;
    }
  }

 private:
  TestResponse readResponse(bool expectBody) {
    asio::read_until(socket_, buffer_, "\r\n\r\n");
    std::istream stream(&buffer_);
    std::string line;
    std::getline(stream, line);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    // "HTTP/1.1 200 OK"
    const auto firstSpace = line.find(' ');
    REQUIRE(firstSpace != std::string::npos);
    TestResponse response;
    response.status = std::stoi(line.substr(firstSpace + 1, 3));

    while (std::getline(stream, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.empty()) break;
      const auto colon = line.find(':');
      REQUIRE(colon != std::string::npos);
      const std::string name = util::toLower(util::trim(line.substr(0, colon)));
      const std::string value = util::trim(line.substr(colon + 1));
      if (name == "set-cookie") {
        response.setCookies.push_back(value);
      } else {
        response.headers.emplace_back(name, value);
      }
    }

    const std::string lengthHeader = response.header("content-length");
    std::size_t length = lengthHeader.empty() ? 0 : static_cast<std::size_t>(std::stoull(lengthHeader));
    if (!expectBody) return response;
    const std::size_t buffered = buffer_.size();
    if (buffered < length) {
      asio::read(socket_, buffer_, asio::transfer_exactly(length - buffered));
    }
    if (length > 0) {
      std::istream bodyStream(&buffer_);
      response.body.resize(length);
      bodyStream.read(response.body.data(), static_cast<std::streamsize>(length));
    }
    return response;
  }

  asio::io_context io_;
  asio::ip::tcp::socket socket_{io_};
  asio::streambuf buffer_;
  std::uint16_t port_;
  bool connected_ = false;
};

// Sends raw bytes and returns everything the server sends until it closes the connection.
std::string rawExchange(std::uint16_t port, const std::string& payload) {
  asio::io_context io;
  asio::ip::tcp::socket socket(io);
  socket.connect(asio::ip::tcp::endpoint(asio::ip::make_address("127.0.0.1"), port));
  asio::write(socket, asio::buffer(payload));
  std::string response;
  std::error_code ec;
  char chunk[4096];
  while (true) {
    const std::size_t n = socket.read_some(asio::buffer(chunk), ec);
    response.append(chunk, n);
    if (ec) break;
  }
  return response;
}

class TestServer {
 public:
  explicit TestServer(Config config)
      : config_(config),
        app_(std::make_unique<App>(config_)),
        server_(std::make_unique<http::HttpServer>(config_, [this](const http::HttpRequest& request) {
          return app_->handle(request);
        })) {
    server_->start();
  }
  ~TestServer() { server_->stop(); }

  std::uint16_t port() const { return server_->port(); }
  App& app() { return *app_; }

 private:
  Config config_;
  std::unique_ptr<App> app_;
  std::unique_ptr<http::HttpServer> server_;
};

nlohmann::json registerPayload(const std::string& username, const std::string& email) {
  return {{"username", username}, {"email", email}, {"password", "Sup3rSecret!"}, {"displayName", "Test " + username}};
}

}  // namespace

TEST_SUITE("http server integration") {
  TEST_CASE("health endpoint reports ok") {
    v0test::TempDir dir("health");
    TestServer server(v0test::testConfig(dir.child("v0.db")));
    TestClient client(server.port());
    TestResponse res = client.request("GET", "/api/v1/health");
    CHECK(res.status == 200);
    CHECK(res.header("content-type") == "application/json; charset=utf-8");
    CHECK(res.header("x-content-type-options") == "nosniff");
    const auto body = res.json();
    CHECK(body["status"] == "ok");
    CHECK(body["database"] == "ok");
    CHECK(body.count("version") == 1);
  }

  TEST_CASE("full account flow: register, session, profile, logout, login") {
    v0test::TempDir dir("flow");
    TestServer server(v0test::testConfig(dir.child("v0.db")));
    TestClient client(server.port());

    // Register
    TestResponse reg = client.request("POST", "/api/v1/auth/register", registerPayload("alice", "alice@example.com").dump());
    CHECK(reg.status == 201);
    const std::string token = reg.cookieValue("v0_session");
    CHECK(token.size() >= 40);
    REQUIRE(reg.setCookies.size() == 1);
    CHECK(reg.setCookies[0].find("HttpOnly") != std::string::npos);
    CHECK(reg.setCookies[0].find("SameSite=Lax") != std::string::npos);
    CHECK(reg.setCookies[0].find("Path=/") != std::string::npos);
    CHECK(reg.setCookies[0].find("Max-Age=2592000") != std::string::npos);
    CHECK(reg.json()["user"]["username"] == "alice");
    CHECK(reg.json()["user"]["displayName"] == "Test alice");
    CHECK(reg.json().count("expiresAt") == 1);
    CHECK(reg.body.find("password") == std::string::npos);

    // The cookie authenticates the session endpoint.
    TestResponse session = client.request("GET", "/api/v1/auth/session", "", {{"Cookie", "v0_session=" + token}});
    CHECK(session.status == 200);
    CHECK(session.json()["user"]["username"] == "alice");

    // A bearer token works too.
    TestResponse me = client.request("GET", "/api/v1/users/me", "", {{"Authorization", "Bearer " + token}});
    CHECK(me.status == 200);
    CHECK(me.json()["user"]["email"].is_null());  // email is not part of the public user

    // Update own profile.
    TestResponse patch = client.request("PATCH", "/api/v1/users/me", R"({"displayName":"Alice A","bio":"Hello!","avatarColor":"#22c55e"})",
                                        {{"Cookie", "v0_session=" + token}});
    CHECK(patch.status == 200);
    CHECK(patch.json()["user"]["displayName"] == "Alice A");
    CHECK(patch.json()["user"]["bio"] == "Hello!");
    CHECK(patch.json()["user"]["avatarColor"] == "#22C55E");

    // Public profile sees the update.
    TestResponse profile = client.request("GET", "/api/v1/users/ALICE");
    CHECK(profile.status == 200);
    CHECK(profile.json()["user"]["displayName"] == "Alice A");
    CHECK(profile.body.find("alice@example.com") == std::string::npos);

    // Logout revokes the session and clears the cookie.
    TestResponse logout = client.request("POST", "/api/v1/auth/logout", "{}", {{"Cookie", "v0_session=" + token}});
    CHECK(logout.status == 204);
    CHECK(logout.body.empty());
    REQUIRE(logout.setCookies.size() == 1);
    CHECK(logout.setCookies[0].rfind("v0_session=;", 0) == 0);
    CHECK(logout.setCookies[0].find("Max-Age=0") != std::string::npos);

    TestResponse afterLogout = client.request("GET", "/api/v1/auth/session", "", {{"Cookie", "v0_session=" + token}});
    CHECK(afterLogout.status == 401);
    CHECK(afterLogout.json()["error"]["code"] == "unauthenticated");

    // Wrong password vs right password.
    TestResponse wrong = client.request("POST", "/api/v1/auth/login", R"({"login":"alice","password":"nope-nope"})");
    CHECK(wrong.status == 401);
    CHECK(wrong.json()["error"]["code"] == "invalid_credentials");
    CHECK(wrong.cookieValue("v0_session").empty());

    TestResponse login = client.request("POST", "/api/v1/auth/login", R"({"login":"alice@example.com","password":"Sup3rSecret!"})");
    CHECK(login.status == 200);
    CHECK(login.json()["user"]["username"] == "alice");
    const std::string token2 = login.cookieValue("v0_session");
    CHECK(!token2.empty());
    CHECK(token2 != token);
    TestResponse session2 = client.request("GET", "/api/v1/auth/session", "", {{"Cookie", "v0_session=" + token2}});
    CHECK(session2.status == 200);
  }

  TEST_CASE("unauthenticated and malformed API requests are rejected properly") {
    v0test::TempDir dir("errors");
    TestServer server(v0test::testConfig(dir.child("v0.db")));
    TestClient client(server.port());

    CHECK(client.request("GET", "/api/v1/auth/session").status == 401);
    CHECK(client.request("GET", "/api/v1/users/me").status == 401);
    CHECK(client.request("GET", "/api/v1/users/me", "", {{"Authorization", "Bearer bogus"}}).status == 401);
    CHECK(client.request("PATCH", "/api/v1/users/me", R"({"bio":"x"})").status == 401);
    CHECK(client.request("GET", "/api/v1/users/nobody").status == 404);

    // Validation errors
    TestResponse invalid = client.request("POST", "/api/v1/auth/register",
                                          R"({"username":"x","email":"bad","password":"short"})");
    CHECK(invalid.status == 422);
    CHECK(invalid.json()["error"]["code"] == "validation_failed");
    CHECK(invalid.json()["error"]["fields"].contains("username"));
    CHECK(invalid.json()["error"]["fields"].contains("email"));
    CHECK(invalid.json()["error"]["fields"].contains("password"));

    // Duplicates
    CHECK(client.request("POST", "/api/v1/auth/register", registerPayload("bob", "bob@example.com").dump()).status == 201);
    TestResponse dup = client.request("POST", "/api/v1/auth/register", registerPayload("BOB", "bob2@example.com").dump());
    CHECK(dup.status == 409);
    CHECK(dup.json()["error"]["code"] == "username_taken");

    // Bad JSON / wrong content type
    TestResponse badJson = client.request("POST", "/api/v1/auth/login", "{not json");
    CHECK(badJson.status == 400);
    CHECK(badJson.json()["error"]["code"] == "invalid_json");
    TestResponse emptyBody = client.request("POST", "/api/v1/auth/login", "");
    CHECK(emptyBody.status == 400);
    TestResponse wrongType = client.request("POST", "/api/v1/auth/login", R"({"login":"bob","password":"x"})",
                                            {{"Content-Type", "text/plain"}});
    CHECK(wrongType.status == 415);

    // Unknown route and wrong method
    TestResponse notFound = client.request("GET", "/api/v1/does-not-exist");
    CHECK(notFound.status == 404);
    CHECK(notFound.json()["error"]["code"] == "not_found");
    TestResponse wrongMethod = client.request("DELETE", "/api/v1/health");
    CHECK(wrongMethod.status == 405);
    CHECK(wrongMethod.header("allow") == "GET");
  }

  TEST_CASE("state-changing cookie requests require an allowed origin (CSRF guard)") {
    v0test::TempDir dir("csrf");
    TestServer server(v0test::testConfig(dir.child("v0.db")));
    TestClient client(server.port());

    TestResponse reg = client.request("POST", "/api/v1/auth/register", registerPayload("carol", "carol@example.com").dump());
    REQUIRE(reg.status == 201);
    const std::string cookie = "v0_session=" + reg.cookieValue("v0_session");

    TestResponse blocked = client.request("PATCH", "/api/v1/users/me", R"({"bio":"hacked"})",
                                          {{"Cookie", cookie}, {"Origin", "http://evil.example"}});
    CHECK(blocked.status == 403);
    CHECK(blocked.json()["error"]["code"] == "invalid_origin");

    TestResponse allowed = client.request("PATCH", "/api/v1/users/me", R"({"bio":"legit"})",
                                          {{"Cookie", cookie}, {"Origin", "http://localhost:3000"}});
    CHECK(allowed.status == 200);
    CHECK(allowed.json()["user"]["bio"] == "legit");

    // Same-origin: Origin matches the Host header.
    TestResponse sameOrigin = client.request("PATCH", "/api/v1/users/me", R"({"bio":"same origin"})",
                                             {{"Cookie", cookie}, {"Origin", "http://127.0.0.1:" + std::to_string(server.port())}});
    CHECK(sameOrigin.status == 200);

    // Bearer-token clients are not subject to cookie CSRF and pass.
    TestResponse bearer = client.request("PATCH", "/api/v1/users/me", R"({"bio":"bearer"})",
                                         {{"Authorization", "Bearer " + reg.cookieValue("v0_session")},
                                          {"Origin", "http://evil.example"}});
    CHECK(bearer.status == 200);
  }

  TEST_CASE("rate limits protect auth endpoints") {
    v0test::TempDir dir("ratelimit");
    Config config = v0test::testConfig(dir.child("v0.db"));
    config.rateLimitAuthPerMinute = 2;
    TestServer server(config);
    TestClient client(server.port());

    CHECK(client.request("POST", "/api/v1/auth/register", registerPayload("dave", "dave@example.com").dump()).status == 201);
    CHECK(client.request("POST", "/api/v1/auth/register", registerPayload("erin", "erin@example.com").dump()).status == 201);
    TestResponse limited = client.request("POST", "/api/v1/auth/register", registerPayload("frank", "frank@example.com").dump());
    CHECK(limited.status == 429);
    CHECK(limited.json()["error"]["code"] == "rate_limited");
    CHECK(limited.header("retry-after") == "60");

    // Login shares the per-IP auth budget and is now also limited.
    TestResponse loginLimited = client.request("POST", "/api/v1/auth/login", R"({"login":"dave","password":"Sup3rSecret!"})");
    CHECK(loginLimited.status == 429);
  }

  TEST_CASE("keep-alive serves several requests on one connection") {
    v0test::TempDir dir("keepalive");
    TestServer server(v0test::testConfig(dir.child("v0.db")));
    TestClient client(server.port());

    TestResponse first = client.request("GET", "/api/v1/health", "", {}, true);
    CHECK(first.status == 200);
    CHECK(first.header("connection") == "keep-alive");
    TestResponse second = client.request("GET", "/api/v1/health", "", {}, true);
    CHECK(second.status == 200);
    TestResponse third = client.request("GET", "/api/v1/nope", "", {}, false);
    CHECK(third.status == 404);
  }

  TEST_CASE("malformed and oversized requests are rejected at the protocol layer") {
    v0test::TempDir dir("protocol");
    Config config = v0test::testConfig(dir.child("v0.db"));
    config.maxBodyBytes = 512;
    TestServer server(config);
    TestClient client(server.port());

    // Malformed request line.
    std::string garbage = rawExchange(server.port(), "GARBAGE\r\n\r\n");
    CHECK(garbage.find("HTTP/1.1 400") != std::string::npos);
    // HTTP/1.1 without Host.
    std::string noHost = rawExchange(server.port(), "GET /api/v1/health HTTP/1.1\r\n\r\n");
    CHECK(noHost.find("HTTP/1.1 400") != std::string::npos);
    // Unsupported HTTP version.
    std::string oldVersion = rawExchange(server.port(), "GET /api/v1/health HTTP/0.9\r\n\r\n");
    CHECK(oldVersion.find("HTTP/1.1 505") != std::string::npos);
    // Chunked transfer encoding is not supported.
    std::string chunked = rawExchange(server.port(),
                                      "POST /api/v1/auth/login HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n");
    CHECK(chunked.find("HTTP/1.1 501") != std::string::npos);

    // Oversized body: Content-Length over the configured limit.
    std::string big(600, 'a');
    TestResponse tooBig = client.request("POST", "/api/v1/auth/register", R"({"username":")" + big + "\"}");
    CHECK(tooBig.status == 413);
    CHECK(tooBig.json()["error"]["code"] == "payload_too_large");

    // Server is still healthy afterwards.
    CHECK(client.request("GET", "/api/v1/health").status == 200);
  }

  TEST_CASE("accounts and sessions persist across a server restart") {
    v0test::TempDir dir("restart");
    const std::string dbPath = dir.child("v0.db");
    std::string cookie;
    std::string username;

    {
      TestServer server(v0test::testConfig(dbPath));
      TestClient client(server.port());
      TestResponse reg = client.request("POST", "/api/v1/auth/register", registerPayload("grace", "grace@example.com").dump());
      REQUIRE(reg.status == 201);
      cookie = "v0_session=" + reg.cookieValue("v0_session");
      username = reg.json()["user"]["username"];
    }

    // New process-equivalent: new App, new database connection to the same file.
    {
      TestServer server(v0test::testConfig(dbPath));
      TestClient client(server.port());
      TestResponse session = client.request("GET", "/api/v1/auth/session", "", {{"Cookie", cookie}});
      CHECK(session.status == 200);
      CHECK(session.json()["user"]["username"] == username);

      TestResponse login = client.request("POST", "/api/v1/auth/login", R"({"login":"grace","password":"Sup3rSecret!"})");
      CHECK(login.status == 200);
      CHECK(login.json()["user"]["email"].is_null());
    }
  }

  TEST_CASE("static web client is served with SPA fallback and traversal protection") {
    v0test::TempDir dir("static");
    const std::string staticDir = dir.child("web");
    std::filesystem::create_directories(staticDir + "/assets");
    auto writeFile = [](const std::string& path, const std::string& content) {
      std::ofstream out(path, std::ios::binary);
      out << content;
    };
    writeFile(staticDir + "/index.html", "<!doctype html><title>v0blox</title>");
    writeFile(staticDir + "/assets/app.js", "console.log('v0blox');");
    writeFile(staticDir + "/assets/app.css", "body{margin:0}");
    writeFile(dir.child("secret.txt"), "top secret");

    Config config = v0test::testConfig(dir.child("v0.db"));
    config.staticDir = staticDir;
    TestServer server(config);
    TestClient client(server.port());

    TestResponse index = client.request("GET", "/");
    CHECK(index.status == 200);
    CHECK(index.header("content-type") == "text/html; charset=utf-8");
    CHECK(index.header("cache-control") == "no-cache");
    CHECK(index.body.find("v0blox") != std::string::npos);

    TestResponse js = client.request("GET", "/assets/app.js");
    CHECK(js.status == 200);
    CHECK(js.header("content-type") == "text/javascript; charset=utf-8");
    CHECK(js.header("cache-control") == "public, max-age=31536000, immutable");

    TestResponse css = client.request("GET", "/assets/app.css");
    CHECK(css.header("content-type") == "text/css; charset=utf-8");

    // Client-side route -> index.html
    TestResponse spa = client.request("GET", "/studio/projects/1", "", {{"Accept", "text/html"}});
    CHECK(spa.status == 200);
    CHECK(spa.header("content-type") == "text/html; charset=utf-8");

    // Missing asset -> JSON 404
    TestResponse missing = client.request("GET", "/assets/missing.js");
    CHECK(missing.status == 404);

    // Path traversal attempts never reach files outside the static root.
    std::string plainTraversal = rawExchange(server.port(), "GET /../secret.txt HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n");
    CHECK(plainTraversal.find("top secret") == std::string::npos);
    TestResponse encodedTraversal = client.request("GET", "/%2e%2e/secret.txt");
    CHECK(encodedTraversal.status == 400);
    CHECK(encodedTraversal.body.find("top secret") == std::string::npos);

    // HEAD returns headers without a body.
    TestResponse head = client.request("HEAD", "/assets/app.js");
    CHECK(head.status == 200);
    CHECK(head.body.empty());
    CHECK(head.header("content-length") == std::to_string(std::string("console.log('v0blox');").size()));

    // Non-GET on static paths is rejected.
    CHECK(client.request("POST", "/index.html", "{}").status == 405);

    // The API still works when static serving is enabled.
    CHECK(client.request("GET", "/api/v1/health").status == 200);
  }

  TEST_CASE("without a static directory, non-API paths return a JSON 404") {
    v0test::TempDir dir("nostatic");
    TestServer server(v0test::testConfig(dir.child("v0.db")));
    TestClient client(server.port());
    TestResponse res = client.request("GET", "/");
    CHECK(res.status == 404);
    CHECK(res.json()["error"]["code"] == "not_found");
  }
}

#pragma once

#include <nlohmann/json.hpp>
#include <memory>
#include <optional>
#include <string>

#include "v0blox/app/static_files.hpp"
#include "v0blox/audit/audit_log.hpp"
#include "v0blox/auth/auth_service.hpp"
#include "v0blox/auth/password.hpp"
#include "v0blox/auth/session_repository.hpp"
#include "v0blox/core/config.hpp"
#include "v0blox/core/error.hpp"
#include "v0blox/core/rate_limiter.hpp"
#include "v0blox/db/database.hpp"
#include "v0blox/http/http_request.hpp"
#include "v0blox/http/http_response.hpp"
#include "v0blox/http/router.hpp"
#include "v0blox/users/user_repository.hpp"
#include "v0blox/users/user_service.hpp"

namespace v0blox {

// Wires all backend modules together and maps HTTP requests to api / static handlers.
// One App instance is shared by all HTTP worker threads; its components are thread-safe.
class App {
 public:
  explicit App(Config config);
  ~App() = default;

  App(const App&) = delete;
  App& operator=(const App&) = delete;

  // Entry point for every request. Never throws: errors become JSON error responses.
  http::HttpResponse handle(const http::HttpRequest& request);

  const Config& config() const { return config_; }
  db::Database& database() { return db_; }

 private:
  void registerRoutes();
  http::HttpResponse handleApi(const http::HttpRequest& request);
  http::HttpResponse handleRegister(const http::HttpRequest& request);
  http::HttpResponse handleLogin(const http::HttpRequest& request);
  http::HttpResponse handleLogout(const http::HttpRequest& request);
  http::HttpResponse handleSession(const http::HttpRequest& request);
  http::HttpResponse handleGetMe(const http::HttpRequest& request);
  http::HttpResponse handlePatchMe(const http::HttpRequest& request);
  http::HttpResponse handleGetUser(const http::HttpRequest& request, const http::RouteParams& params);
  http::HttpResponse handleHealth(const http::HttpRequest& request);

  AuthContext requireAuth(const http::HttpRequest& request);
  static std::optional<std::string> extractToken(const http::HttpRequest& request);
  static nlohmann::json parseJsonBody(const http::HttpRequest& request);
  bool isOriginAllowed(const http::HttpRequest& request) const;
  void appendSessionCookie(http::HttpResponse& response, const std::string& token, int maxAgeSeconds) const;
  static http::HttpResponse errorResponse(const ApiError& error);

  // Declared in dependency order: members are initialised top to bottom.
  Config config_;
  db::Database db_;
  UserRepository users_;
  SessionRepository sessions_;
  AuditLog audit_;
  PasswordHasher hasher_;
  AuthService auth_;
  UserService userService_;
  StaticFiles staticFiles_;
  http::Router router_;
  RateLimiter rateLimiter_;
};

}  // namespace v0blox

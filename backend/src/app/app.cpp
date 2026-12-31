#include "v0blox/app/app.hpp"

#include <chrono>
#include <vector>

#include "v0blox/core/error.hpp"
#include "v0blox/core/logger.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/db/migrations.hpp"

namespace v0blox {

namespace {
constexpr const char* kSessionCookieName = "v0_session";
constexpr const char* kApiPrefix = "/api/";
}  // namespace

App::App(Config config)
    : config_(std::move(config)),
      db_(config_.dbPath),
      users_(db_),
      sessions_(db_),
      audit_(db_),
      hasher_(PasswordHasher::Params{config_.argon2MemoryKib, config_.argon2Iterations, config_.argon2Parallelism}),
      auth_(db_, users_, sessions_, audit_, hasher_, config_.sessionTtlSeconds, config_.sessionTouchIntervalSeconds),
      userService_(db_, users_, audit_),
      staticFiles_(config_.staticDir) {
  db::runMigrations(db_);
  const int removed = auth_.removeExpiredSessions();
  if (removed > 0) Logger::info("removed expired sessions", {{"count", std::to_string(removed)}});
  registerRoutes();
}

void App::registerRoutes() {
  router_.add("POST", "/api/v1/auth/register", [this](const auto& req, const auto&) { return handleRegister(req); });
  router_.add("POST", "/api/v1/auth/login", [this](const auto& req, const auto&) { return handleLogin(req); });
  router_.add("POST", "/api/v1/auth/logout", [this](const auto& req, const auto&) { return handleLogout(req); });
  router_.add("GET", "/api/v1/auth/session", [this](const auto& req, const auto&) { return handleSession(req); });
  router_.add("GET", "/api/v1/users/me", [this](const auto& req, const auto&) { return handleGetMe(req); });
  router_.add("PATCH", "/api/v1/users/me", [this](const auto& req, const auto&) { return handlePatchMe(req); });
  router_.add("GET", "/api/v1/users/:username",
              [this](const auto& req, const auto& params) { return handleGetUser(req, params); });
  router_.add("GET", "/api/v1/health", [this](const auto& req, const auto&) { return handleHealth(req); });
}

http::HttpResponse App::errorResponse(const ApiError& error) {
  http::HttpResponse res = http::HttpResponse::json(error.status(), error.toJson());
  if (error.status() == 429) res.setHeader("Retry-After", "60");
  return res;
}

http::HttpResponse App::handle(const http::HttpRequest& request) {
  const auto started = std::chrono::steady_clock::now();
  http::HttpResponse response;

  if (request.path.rfind(kApiPrefix, 0) == 0) {
    try {
      response = handleApi(request);
    } catch (const ApiError& error) {
      response = errorResponse(error);
    } catch (const std::exception& e) {
      Logger::error("unhandled exception while handling API request",
                    {{"method", request.method}, {"path", logQuote(request.path)}, {"error", logQuote(e.what())}});
      response = errorResponse(ApiError::internal());
    }
  } else {
    auto staticResponse = staticFiles_.serve(request);
    if (staticResponse) {
      response = std::move(*staticResponse);
    } else {
      response = http::HttpResponse::json(
          404, {{"error", {{"code", "not_found"}, {"message", "Not found. The web client is not being served here."}}}});
    }
  }

  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
  Logger::info("request", {{"method", request.method},
                           {"path", logQuote(request.path)},
                           {"status", std::to_string(response.status)},
                           {"ms", std::to_string(elapsed)},
                           {"ip", logQuote(request.remoteIp)}});
  return response;
}

http::HttpResponse App::handleApi(const http::HttpRequest& request) {
  const std::string& ip = request.remoteIp;

  // Coarse per-IP budget for every API route.
  if (!rateLimiter_.allow("api:" + ip, config_.rateLimitApiPerMinute, 60)) {
    throw ApiError::tooManyRequests();
  }

  // CSRF guard: state-changing requests authenticated by cookie must come from an allowed origin.
  const bool safeMethod = request.method == "GET" || request.method == "HEAD" || request.method == "OPTIONS";
  if (!safeMethod && !extractToken(request)) {
    // No credentials at all: handlers will answer 401 where needed.
  } else if (!safeMethod && request.header("authorization").empty() && !isOriginAllowed(request)) {
    throw ApiError::forbidden("invalid_origin", "This request came from an origin that is not allowed.");
  }

  return router_.dispatch(request);
}

std::optional<std::string> App::extractToken(const http::HttpRequest& request) {
  const std::string auth = request.header("authorization");
  if (!auth.empty()) {
    if (auth.size() > 7 && util::toLower(auth.substr(0, 7)) == "bearer ") {
      std::string token = util::trim(auth.substr(7));
      if (!token.empty()) return token;
    }
    return std::nullopt;
  }
  auto cookie = request.cookie(kSessionCookieName);
  if (cookie && !cookie->empty()) return cookie;
  return std::nullopt;
}

nlohmann::json App::parseJsonBody(const http::HttpRequest& request) {
  const std::string contentType = util::toLower(request.header("content-type"));
  if (!contentType.empty() && contentType.rfind("application/json", 0) != 0) {
    throw ApiError(415, "unsupported_media_type", "Content-Type must be application/json.");
  }
  if (request.body.empty()) throw ApiError::badRequest("invalid_json", "Request body must be JSON.");
  nlohmann::json parsed = nlohmann::json::parse(request.body, nullptr, false);
  if (parsed.is_discarded()) throw ApiError::badRequest("invalid_json", "Request body is not valid JSON.");
  return parsed;
}

bool App::isOriginAllowed(const http::HttpRequest& request) const {
  const std::string origin = util::toLower(request.header("origin"));
  if (origin.empty()) return true;  // non-browser clients do not send Origin
  if (!config_.publicOrigin.empty() && origin == util::toLower(config_.publicOrigin)) return true;

  std::size_t pos = 0;
  while (pos <= config_.allowedOrigins.size()) {
    std::size_t comma = config_.allowedOrigins.find(',', pos);
    if (comma == std::string::npos) comma = config_.allowedOrigins.size();
    const std::string allowed = util::toLower(util::trim(std::string_view(config_.allowedOrigins).substr(pos, comma - pos)));
    if (!allowed.empty() && (allowed == "*" || allowed == origin)) return true;
    if (comma == config_.allowedOrigins.size()) break;
    pos = comma + 1;
  }

  // Same-origin: scheme://host[:port] in Origin vs the Host header.
  const auto schemeEnd = origin.find("://");
  const std::string host = util::toLower(request.header("host"));
  if (schemeEnd != std::string::npos && !host.empty() && origin.substr(schemeEnd + 3) == host) return true;
  return false;
}

AuthContext App::requireAuth(const http::HttpRequest& request) {
  auto token = extractToken(request);
  if (!token) throw ApiError::unauthenticated();
  auto context = auth_.authenticate(*token);
  if (!context) throw ApiError::unauthenticated("Your session has expired. Sign in again.");
  return std::move(*context);
}

void App::appendSessionCookie(http::HttpResponse& response, const std::string& token, int maxAgeSeconds) const {
  std::string cookie = std::string(kSessionCookieName) + "=" + token + "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" +
                       std::to_string(maxAgeSeconds);
  if (config_.secureCookies) cookie += "; Secure";
  response.appendHeader("Set-Cookie", cookie);
}

http::HttpResponse App::handleRegister(const http::HttpRequest& request) {
  const std::string& ip = request.remoteIp;
  if (!rateLimiter_.allow("auth-ip:" + ip, config_.rateLimitAuthPerMinute, 60)) {
    throw ApiError::tooManyRequests("Too many sign-up attempts. Try again in a minute.");
  }
  const nlohmann::json body = parseJsonBody(request);
  AuthResult result = auth_.registerAccount(body, ip, request.header("user-agent"));
  http::HttpResponse response =
      http::HttpResponse::json(201, {{"user", result.user.toJson()}, {"expiresAt", util::formatIso8601(result.expiresAtUnix)}});
  appendSessionCookie(response, result.token, config_.sessionTtlSeconds);
  return response;
}

http::HttpResponse App::handleLogin(const http::HttpRequest& request) {
  const std::string& ip = request.remoteIp;
  if (!rateLimiter_.allow("auth-ip:" + ip, config_.rateLimitAuthPerMinute, 60)) {
    throw ApiError::tooManyRequests("Too many sign-in attempts. Try again in a minute.");
  }
  const nlohmann::json body = parseJsonBody(request);

  // Per-account throttle protects a single account from distributed guessing.
  std::string accountKey;
  if (body.is_object()) {
    const auto it = body.find("login");
    if (it != body.end() && it->is_string()) accountKey = util::toLower(util::trim(it->get<std::string>()));
  }
  if (!accountKey.empty() &&
      !rateLimiter_.allow("login-acct:" + accountKey, config_.rateLimitLoginPerAccount, 300)) {
    throw ApiError::tooManyRequests("Too many sign-in attempts for this account. Try again in a few minutes.");
  }

  AuthResult result = auth_.login(body, ip, request.header("user-agent"));
  http::HttpResponse response =
      http::HttpResponse::json(200, {{"user", result.user.toJson()}, {"expiresAt", util::formatIso8601(result.expiresAtUnix)}});
  appendSessionCookie(response, result.token, config_.sessionTtlSeconds);
  return response;
}

http::HttpResponse App::handleLogout(const http::HttpRequest& request) {
  if (auto token = extractToken(request)) auth_.logout(*token, request.remoteIp);
  http::HttpResponse response = http::HttpResponse::noContent();
  appendSessionCookie(response, "", 0);
  return response;
}

http::HttpResponse App::handleSession(const http::HttpRequest& request) {
  AuthContext context = requireAuth(request);
  return http::HttpResponse::json(
      200, {{"user", toPublicUser(context.user).toJson()}, {"expiresAt", util::formatIso8601(context.expiresAtUnix)}});
}

http::HttpResponse App::handleGetMe(const http::HttpRequest& request) {
  AuthContext context = requireAuth(request);
  return http::HttpResponse::json(200, {{"user", toPublicUser(context.user).toJson()}});
}

http::HttpResponse App::handlePatchMe(const http::HttpRequest& request) {
  AuthContext context = requireAuth(request);
  const nlohmann::json body = parseJsonBody(request);
  PublicUser updated = userService_.updateOwnProfile(context.user.id, body, request.remoteIp);
  return http::HttpResponse::json(200, {{"user", updated.toJson()}});
}

http::HttpResponse App::handleGetUser(const http::HttpRequest& request, const http::RouteParams& params) {
  (void)request;
  auto username = params.get("username");
  if (!username) throw ApiError::notFound("User not found.");
  PublicUser user = userService_.getByUsername(*username);
  return http::HttpResponse::json(200, {{"user", user.toJson()}});
}

http::HttpResponse App::handleHealth(const http::HttpRequest& request) {
  (void)request;
  bool databaseOk = true;
  try {
    db_.query("SELECT 1", {}, [](const db::Row&) {});
  } catch (const std::exception& e) {
    databaseOk = false;
    Logger::error("health check: database query failed", {{"error", logQuote(e.what())}});
  }
  return http::HttpResponse::json(databaseOk ? 200 : 503,
                                  {{"status", databaseOk ? "ok" : "degraded"},
                                   {"version", V0_VERSION},
                                   {"database", databaseOk ? "ok" : "unavailable"},
                                   {"time", util::formatIso8601(util::nowUnixSeconds())}});
}

}  // namespace v0blox

#include "v0blox/core/config.hpp"

#include <cstdlib>
#include <stdexcept>
#include <string>

#include "v0blox/core/util.hpp"

namespace v0blox {

namespace {
std::string envOr(const char* name, const std::string& fallback) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') return fallback;
  return v;
}

std::int64_t envInt(const char* name, std::int64_t fallback, std::int64_t minValue, std::int64_t maxValue) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') return fallback;
  auto parsed = util::parseInt64(v);
  if (!parsed || *parsed < minValue || *parsed > maxValue) {
    throw std::runtime_error(std::string("invalid value for environment variable ") + name);
  }
  return *parsed;
}

bool envBool(const char* name, bool fallback) {
  const char* v = std::getenv(name);
  if (v == nullptr || *v == '\0') return fallback;
  std::string s = util::toLower(v);
  if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
  if (s == "0" || s == "false" || s == "no" || s == "off") return false;
  throw std::runtime_error(std::string("invalid boolean for environment variable ") + name);
}
}  // namespace

Config Config::fromEnv() {
  Config c;
  c.host = envOr("V0_HOST", c.host);
  c.port = static_cast<uint16_t>(envInt("V0_PORT", c.port, 1, 65535));
  c.dbPath = envOr("V0_DB_PATH", c.dbPath);
  c.staticDir = envOr("V0_STATIC_DIR", c.staticDir);
  c.publicOrigin = envOr("V0_PUBLIC_ORIGIN", c.publicOrigin);
  c.allowedOrigins = envOr("V0_ALLOWED_ORIGINS", c.allowedOrigins);
  c.secureCookies = envBool("V0_SECURE_COOKIES", c.secureCookies);
  c.sessionTtlSeconds = static_cast<int>(envInt("V0_SESSION_TTL_SECONDS", c.sessionTtlSeconds, 60, 365 * 24 * 3600));
  c.sessionTouchIntervalSeconds =
      static_cast<int>(envInt("V0_SESSION_TOUCH_SECONDS", c.sessionTouchIntervalSeconds, 0, 24 * 3600));
  c.argon2MemoryKib = static_cast<uint32_t>(envInt("V0_ARGON2_MEMORY_KIB", c.argon2MemoryKib, 1024, 1024 * 1024));
  c.argon2Iterations = static_cast<uint32_t>(envInt("V0_ARGON2_ITERATIONS", c.argon2Iterations, 1, 20));
  c.argon2Parallelism = static_cast<uint32_t>(envInt("V0_ARGON2_PARALLELISM", c.argon2Parallelism, 1, 16));
  c.maxBodyBytes = static_cast<std::size_t>(envInt("V0_MAX_BODY_BYTES", static_cast<std::int64_t>(c.maxBodyBytes), 1024, 16 * 1024 * 1024));
  c.requestTimeoutSeconds = static_cast<int>(envInt("V0_REQUEST_TIMEOUT_SECONDS", c.requestTimeoutSeconds, 1, 600));
  c.rateLimitAuthPerMinute = static_cast<int>(envInt("V0_RATE_LIMIT_AUTH_PER_MINUTE", c.rateLimitAuthPerMinute, 1, 100000));
  c.rateLimitLoginPerAccount = static_cast<int>(envInt("V0_RATE_LIMIT_LOGIN_PER_ACCOUNT", c.rateLimitLoginPerAccount, 1, 100000));
  c.rateLimitApiPerMinute = static_cast<int>(envInt("V0_RATE_LIMIT_API_PER_MINUTE", c.rateLimitApiPerMinute, 1, 1000000));
  c.logLevel = envOr("V0_LOG_LEVEL", c.logLevel);
  c.workerThreads = static_cast<int>(envInt("V0_WORKERS", c.workerThreads, 0, 64));
  return c;
}

}  // namespace v0blox

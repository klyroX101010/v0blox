#pragma once

#include <cstdint>
#include <string>

namespace v0blox {

// Runtime configuration. Values come from environment variables (12-factor style)
// with safe local-development defaults.
struct Config {
  std::string host = "127.0.0.1";
  uint16_t port = 8080;

  // Persistence
  std::string dbPath = "data/v0blox.db";

  // Web
  std::string staticDir;              // directory with built web client; empty = static serving off
  std::string publicOrigin;           // e.g. https://v0blox.example (production origin)
  std::string allowedOrigins = "http://localhost:3000,http://127.0.0.1:3000,http://localhost:5173";  // comma separated
  bool secureCookies = false;         // set true when served over HTTPS

  // Sessions
  int sessionTtlSeconds = 30 * 24 * 3600;
  int sessionTouchIntervalSeconds = 300;  // update last_seen_at at most this often

  // Password hashing (Argon2id). Defaults are the OWASP minimum recommendation.
  uint32_t argon2MemoryKib = 19456;
  uint32_t argon2Iterations = 2;
  uint32_t argon2Parallelism = 1;

  // HTTP / rate limiting
  std::size_t maxBodyBytes = 1024 * 1024;  // 1 MiB
  int requestTimeoutSeconds = 30;
  int rateLimitAuthPerMinute = 10;         // register + login, per IP, each
  int rateLimitLoginPerAccount = 10;       // login attempts per account per 5 minutes
  int rateLimitApiPerMinute = 600;         // all API routes per IP

  // Threads
  std::string logLevel = "info";
  int workerThreads = 0;  // 0 = auto (min(4, hardware_concurrency))

  // Reads configuration from the environment. Throws std::runtime_error on invalid values.
  static Config fromEnv();
};

}  // namespace v0blox

#pragma once

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "v0blox/core/config.hpp"

namespace v0test {

// Temporary directory removed when the object goes out of scope.
class TempDir {
 public:
  explicit TempDir(const std::string& label) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = std::filesystem::temp_directory_path() / ("v0blox-test-" + label + "-" + std::to_string(stamp));
    std::filesystem::create_directories(path_);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }
  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }
  std::string child(const std::string& name) const { return (path_ / name).string(); }

 private:
  std::filesystem::path path_;
};

// Configuration with fast password hashing and an ephemeral port.
inline v0blox::Config testConfig(const std::string& dbPath) {
  v0blox::Config config;
  config.host = "127.0.0.1";
  config.port = 0;
  config.dbPath = dbPath;
  config.argon2MemoryKib = 1024;
  config.argon2Iterations = 1;
  config.argon2Parallelism = 1;
  config.workerThreads = 2;
  config.requestTimeoutSeconds = 10;
  config.allowedOrigins = "http://localhost:3000";
  config.rateLimitAuthPerMinute = 1000;
  config.rateLimitLoginPerAccount = 1000;
  config.rateLimitApiPerMinute = 100000;
  config.logLevel = "error";
  return config;
}

}  // namespace v0test

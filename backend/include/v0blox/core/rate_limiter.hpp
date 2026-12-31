#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>

namespace v0blox {

// Fixed-window, in-memory rate limiter. Good enough for a single backend process.
// A shared Redis-backed limiter is planned for horizontal scaling (see TODO.md).
class RateLimiter {
 public:
  // Returns true when the request is allowed. Consumes one unit when allowed.
  bool allow(const std::string& key, int limit, int windowSeconds);

  // Clears all buckets (used by tests).
  void reset();

 private:
  struct Bucket {
    std::int64_t windowStart = 0;
    int count = 0;
  };
  void maybeSweep(std::int64_t now);

  std::mutex mutex_;
  std::unordered_map<std::string, Bucket> buckets_;
  std::int64_t lastSweep_ = 0;
};

}  // namespace v0blox

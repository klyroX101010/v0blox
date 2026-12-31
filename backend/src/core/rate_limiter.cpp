#include "v0blox/core/rate_limiter.hpp"

#include "v0blox/core/util.hpp"

namespace v0blox {

bool RateLimiter::allow(const std::string& key, int limit, int windowSeconds) {
  if (limit <= 0 || windowSeconds <= 0) return true;
  const std::int64_t now = util::nowUnixSeconds();
  const std::int64_t window = now / windowSeconds;
  std::lock_guard<std::mutex> lock(mutex_);
  maybeSweep(now);
  auto& bucket = buckets_[key];
  if (bucket.windowStart != window) {
    bucket.windowStart = window;
    bucket.count = 0;
  }
  if (bucket.count >= limit) return false;
  ++bucket.count;
  return true;
}

void RateLimiter::maybeSweep(std::int64_t now) {
  if (now - lastSweep_ < 60 && buckets_.size() < 10000) return;
  lastSweep_ = now;
  for (auto it = buckets_.begin(); it != buckets_.end();) {
    if (now - it->second.windowStart > 3600) {
      it = buckets_.erase(it);
    } else {
      ++it;
    }
  }
}

void RateLimiter::reset() {
  std::lock_guard<std::mutex> lock(mutex_);
  buckets_.clear();
  lastSweep_ = 0;
}

}  // namespace v0blox

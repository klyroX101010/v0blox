#pragma once

#include <optional>
#include <string>

#include "v0blox/db/database.hpp"

namespace v0blox {

struct SessionRecord {
  std::int64_t id = 0;
  std::int64_t userId = 0;
  std::string tokenHash;
  std::string createdAt;
  std::string expiresAt;
  std::string lastSeenAt;
};

// Stores only the BLAKE2b hash of a session token, never the token itself.
class SessionRepository {
 public:
  explicit SessionRepository(db::Database& db) : db_(db) {}

  std::int64_t create(std::int64_t userId, const std::string& tokenHash, std::int64_t expiresAtUnix,
                      const std::string& ip, const std::string& userAgent);
  std::optional<SessionRecord> findByTokenHash(const std::string& tokenHash);
  void touch(std::int64_t sessionId, std::int64_t nowUnix);
  void removeByTokenHash(const std::string& tokenHash);
  int removeExpired(std::int64_t nowUnix);
  int removeAllForUser(std::int64_t userId);

 private:
  db::Database& db_;
};

}  // namespace v0blox

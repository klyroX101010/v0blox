#include "v0blox/auth/session_repository.hpp"

#include "v0blox/core/util.hpp"

namespace v0blox {

std::int64_t SessionRepository::create(std::int64_t userId, const std::string& tokenHash, std::int64_t expiresAtUnix,
                                       const std::string& ip, const std::string& userAgent) {
  const std::int64_t now = util::nowUnixSeconds();
  const std::string nowIso = util::formatIso8601(now);
  return db_.insert(
      "INSERT INTO sessions (user_id, token_hash, created_at, expires_at, last_seen_at, ip, user_agent) "
      "VALUES (?, ?, ?, ?, ?, ?, ?)",
      {userId, tokenHash, nowIso, util::formatIso8601(expiresAtUnix), nowIso, ip, userAgent.substr(0, 256)});
}

std::optional<SessionRecord> SessionRepository::findByTokenHash(const std::string& tokenHash) {
  std::optional<SessionRecord> result;
  db_.query("SELECT id, user_id, token_hash, created_at, expires_at, last_seen_at FROM sessions WHERE token_hash = ?",
            {tokenHash}, [&](const db::Row& row) {
              SessionRecord s;
              s.id = row.int64(0);
              s.userId = row.int64(1);
              s.tokenHash = row.text(2);
              s.createdAt = row.text(3);
              s.expiresAt = row.text(4);
              s.lastSeenAt = row.text(5);
              result = std::move(s);
            });
  return result;
}

void SessionRepository::touch(std::int64_t sessionId, std::int64_t nowUnix) {
  db_.run("UPDATE sessions SET last_seen_at = ? WHERE id = ?", {util::formatIso8601(nowUnix), sessionId});
}

void SessionRepository::removeByTokenHash(const std::string& tokenHash) {
  db_.run("DELETE FROM sessions WHERE token_hash = ?", {tokenHash});
}

int SessionRepository::removeExpired(std::int64_t nowUnix) {
  const auto changes = db_.run("DELETE FROM sessions WHERE expires_at <= ?", {util::formatIso8601(nowUnix)});
  return static_cast<int>(changes);
}

int SessionRepository::removeAllForUser(std::int64_t userId) {
  const auto changes = db_.run("DELETE FROM sessions WHERE user_id = ?", {userId});
  return static_cast<int>(changes);
}

}  // namespace v0blox

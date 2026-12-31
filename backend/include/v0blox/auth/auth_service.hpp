#pragma once

#include <nlohmann/json.hpp>
#include <cstdint>
#include <optional>
#include <string>

#include "v0blox/audit/audit_log.hpp"
#include "v0blox/auth/password.hpp"
#include "v0blox/auth/session_repository.hpp"
#include "v0blox/db/database.hpp"
#include "v0blox/users/user.hpp"
#include "v0blox/users/user_repository.hpp"

namespace v0blox {

struct AuthResult {
  PublicUser user;
  std::string token;        // raw session token; only returned to the client once (cookie)
  std::int64_t expiresAtUnix = 0;
};

struct AuthContext {
  UserRecord user;
  std::int64_t sessionId = 0;
  std::string tokenHash;
  std::int64_t expiresAtUnix = 0;
};

// Account and session logic: registration, sign-in, sign-out and session validation.
class AuthService {
 public:
  AuthService(db::Database& db, UserRepository& users, SessionRepository& sessions, AuditLog& audit,
              PasswordHasher hasher, int sessionTtlSeconds, int touchIntervalSeconds);

  // body: { email, username, password, displayName? }. Throws ApiError on invalid input.
  AuthResult registerAccount(const nlohmann::json& body, const std::string& ip, const std::string& userAgent);

  // body: { login, password }. "login" is an email address or a username.
  AuthResult login(const nlohmann::json& body, const std::string& ip, const std::string& userAgent);

  // Revokes the session for this token. Safe to call with an empty or unknown token.
  void logout(const std::string& token, const std::string& ip);

  // Returns the session context for a valid, non-expired token; nullopt otherwise.
  std::optional<AuthContext> authenticate(const std::string& token);

  int removeExpiredSessions();

 private:
  AuthResult issueSession(const UserRecord& user, const std::string& ip, const std::string& userAgent);
  void verifyDummyPassword(const std::string& password);

  db::Database& db_;
  UserRepository& users_;
  SessionRepository& sessions_;
  AuditLog& audit_;
  PasswordHasher hasher_;
  int sessionTtlSeconds_;
  int touchIntervalSeconds_;
};

}  // namespace v0blox

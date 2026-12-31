#include "v0blox/auth/auth_service.hpp"

#include <mutex>

#include "v0blox/core/json_body.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/core/validation.hpp"

namespace v0blox {

namespace {
// Equalises response time between "unknown account" and "wrong password".
constexpr const char* kDummyPassword = "v0blox-timing-equaliser-password";
}  // namespace

AuthService::AuthService(db::Database& db, UserRepository& users, SessionRepository& sessions, AuditLog& audit,
                         PasswordHasher hasher, int sessionTtlSeconds, int touchIntervalSeconds)
    : db_(db),
      users_(users),
      sessions_(sessions),
      audit_(audit),
      hasher_(std::move(hasher)),
      sessionTtlSeconds_(sessionTtlSeconds),
      touchIntervalSeconds_(touchIntervalSeconds) {}

void AuthService::verifyDummyPassword(const std::string& password) {
  static std::once_flag once;
  static std::string dummyHash;
  std::call_once(once, [this] { dummyHash = hasher_.hash(kDummyPassword); });
  hasher_.verify(password, dummyHash);
}

AuthResult AuthService::issueSession(const UserRecord& user, const std::string& ip, const std::string& userAgent) {
  // 32 random bytes -> 43 base64url characters. Only the hash is stored.
  const std::string token = util::randomToken(32);
  const std::string tokenHash = util::blake2b256Hex(token);
  const std::int64_t expiresAt = util::nowUnixSeconds() + sessionTtlSeconds_;
  sessions_.create(user.id, tokenHash, expiresAt, ip, userAgent);
  AuthResult result;
  result.user = toPublicUser(user);
  result.token = token;
  result.expiresAtUnix = expiresAt;
  return result;
}

AuthResult AuthService::registerAccount(const nlohmann::json& body, const std::string& ip,
                                        const std::string& userAgent) {
  const nlohmann::json& object = json_body::requireObject(body);
  validation::FieldErrors errors;

  auto rawEmail = json_body::stringField(object, "email", errors);
  auto rawUsername = json_body::stringField(object, "username", errors);
  auto rawPassword = json_body::stringField(object, "password", errors);
  auto rawDisplayName = json_body::stringField(object, "displayName", errors);

  if (!rawEmail) {
    errors.add("email", "This field is required.");
  } else if (auto error = validation::email(util::trim(*rawEmail))) {
    errors.add("email", *error);
  }

  std::string username;
  if (!rawUsername) {
    errors.add("username", "This field is required.");
  } else {
    username = util::trim(*rawUsername);
    if (auto error = validation::username(username)) errors.add("username", *error);
  }

  if (!rawPassword) {
    errors.add("password", "This field is required.");
  } else if (auto error = validation::password(*rawPassword)) {
    errors.add("password", *error);
  }

  std::string displayName;
  if (rawDisplayName) {
    displayName = util::trim(*rawDisplayName);
    if (auto error = validation::displayName(displayName)) errors.add("displayName", *error);
  } else if (object.contains("displayName") && !object["displayName"].is_null()) {
    // wrong type; error already recorded
  } else {
    displayName = username;  // default to username
  }

  if (!errors.empty()) throw ApiError::validation(errors.toJson());

  const std::string email = util::trim(*rawEmail);
  // Hash outside the database transaction: Argon2id is deliberately slow.
  const std::string passwordHash = hasher_.hash(*rawPassword);

  std::int64_t userId = 0;
  db_.transaction([&] {
    NewUser record;
    record.username = username;
    record.email = email;
    record.displayName = displayName;
    record.passwordHash = passwordHash;
    userId = users_.create(record);
    audit_.record(userId, "user.registered", username, ip);
  });

  auto created = users_.findById(userId);
  if (!created) throw ApiError::internal();
  removeExpiredSessions();
  return issueSession(*created, ip, userAgent);
}

AuthResult AuthService::login(const nlohmann::json& body, const std::string& ip, const std::string& userAgent) {
  const nlohmann::json& object = json_body::requireObject(body);
  validation::FieldErrors errors;
  auto rawLogin = json_body::stringField(object, "login", errors);
  auto rawPassword = json_body::stringField(object, "password", errors);
  if (!rawLogin) errors.add("login", "This field is required.");
  if (!rawPassword) errors.add("password", "This field is required.");
  if (!errors.empty()) throw ApiError::validation(errors.toJson());

  const std::string identifier = util::trim(*rawLogin);
  if (identifier.empty()) throw ApiError::validation({{"login", "This field is required."}});

  std::optional<UserRecord> user;
  if (identifier.find('@') != std::string::npos) {
    user = users_.findByEmail(identifier);
  } else {
    user = users_.findByUsername(identifier);
  }

  if (!user) {
    verifyDummyPassword(*rawPassword);
    audit_.record(std::nullopt, "user.login_failed", identifier.substr(0, 64), ip, {{"reason", "unknown_account"}});
    throw ApiError(401, "invalid_credentials", "Incorrect login or password.");
  }
  if (!hasher_.verify(*rawPassword, user->passwordHash)) {
    audit_.record(user->id, "user.login_failed", user->username, ip, {{"reason", "wrong_password"}});
    throw ApiError(401, "invalid_credentials", "Incorrect login or password.");
  }
  if (user->status == "banned") {
    audit_.record(user->id, "user.login_blocked", user->username, ip, {{"reason", "banned"}});
    throw ApiError::forbidden("account_disabled", "This account has been disabled.");
  }

  audit_.record(user->id, "user.login", user->username, ip);
  removeExpiredSessions();
  return issueSession(*user, ip, userAgent);
}

void AuthService::logout(const std::string& token, const std::string& ip) {
  if (token.empty()) return;
  const std::string tokenHash = util::blake2b256Hex(token);
  auto session = sessions_.findByTokenHash(tokenHash);
  if (!session) return;
  sessions_.removeByTokenHash(tokenHash);
  audit_.record(session->userId, "user.logout", "", ip);
}

std::optional<AuthContext> AuthService::authenticate(const std::string& token) {
  if (token.empty()) return std::nullopt;
  const std::string tokenHash = util::blake2b256Hex(token);
  auto session = sessions_.findByTokenHash(tokenHash);
  if (!session) return std::nullopt;

  const std::int64_t now = util::nowUnixSeconds();
  std::int64_t expiresAt = 0;
  try {
    expiresAt = util::parseIso8601(session->expiresAt);
  } catch (const std::exception&) {
    sessions_.removeByTokenHash(tokenHash);
    return std::nullopt;
  }
  if (expiresAt <= now) {
    sessions_.removeByTokenHash(tokenHash);
    return std::nullopt;
  }

  auto user = users_.findById(session->userId);
  if (!user || user->status == "banned") return std::nullopt;

  std::int64_t lastSeen = 0;
  try {
    lastSeen = util::parseIso8601(session->lastSeenAt);
  } catch (const std::exception&) {
    lastSeen = 0;
  }
  if (now - lastSeen >= touchIntervalSeconds_) {
    sessions_.touch(session->id, now);
  }

  AuthContext ctx;
  ctx.user = std::move(*user);
  ctx.sessionId = session->id;
  ctx.tokenHash = tokenHash;
  ctx.expiresAtUnix = expiresAt;
  return ctx;
}

int AuthService::removeExpiredSessions() { return sessions_.removeExpired(util::nowUnixSeconds()); }

}  // namespace v0blox

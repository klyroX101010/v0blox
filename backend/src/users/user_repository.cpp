#include "v0blox/users/user_repository.hpp"

#include "v0blox/core/error.hpp"
#include "v0blox/core/util.hpp"

namespace v0blox {

namespace {
constexpr const char* kUserColumns =
    "id, username, email, display_name, bio, avatar_color, password_hash, role, status, created_at, updated_at";
}  // namespace

UserRecord UserRepository::mapRow(const db::Row& row) {
  UserRecord u;
  u.id = row.int64(0);
  u.username = row.text(1);
  u.email = row.text(2);
  u.displayName = row.text(3);
  u.bio = row.text(4);
  u.avatarColor = row.text(5);
  u.passwordHash = row.text(6);
  u.role = row.text(7);
  u.status = row.text(8);
  u.createdAt = row.text(9);
  u.updatedAt = row.text(10);
  return u;
}

std::optional<UserRecord> UserRepository::findById(std::int64_t id) {
  std::optional<UserRecord> result;
  db_.query(std::string("SELECT ") + kUserColumns + " FROM users WHERE id = ?", {id},
            [&](const db::Row& row) { result = mapRow(row); });
  return result;
}

std::optional<UserRecord> UserRepository::findByUsername(const std::string& username) {
  std::optional<UserRecord> result;
  db_.query(std::string("SELECT ") + kUserColumns + " FROM users WHERE username_lower = ?",
            {util::toLower(username)}, [&](const db::Row& row) { result = mapRow(row); });
  return result;
}

std::optional<UserRecord> UserRepository::findByEmail(const std::string& email) {
  std::optional<UserRecord> result;
  db_.query(std::string("SELECT ") + kUserColumns + " FROM users WHERE email_lower = ?", {util::toLower(util::trim(email))},
            [&](const db::Row& row) { result = mapRow(row); });
  return result;
}

std::int64_t UserRepository::create(const NewUser& user) {
  const std::string now = util::formatIso8601(util::nowUnixSeconds());
  return db_.transaction([&]() -> std::int64_t {
    // BEGIN IMMEDIATE serialises writers, so this check is race-free.
    if (findByUsername(user.username)) {
      throw ApiError::conflict("username_taken", "That username is already taken.", {{"username", "That username is already taken."}});
    }
    if (findByEmail(user.email)) {
      throw ApiError::conflict("email_taken", "An account with that email already exists.", {{"email", "An account with that email already exists."}});
    }
    return db_.insert(
        "INSERT INTO users (username, username_lower, email, email_lower, display_name, bio, avatar_color, password_hash, "
        "role, status, created_at, updated_at) VALUES (?, ?, ?, ?, ?, '', '#6366F1', ?, ?, 'active', ?, ?)",
        {user.username, util::toLower(user.username), util::trim(user.email), util::toLower(util::trim(user.email)),
         user.displayName, user.passwordHash, user.role, now, now});
  });
}

void UserRepository::updateProfile(std::int64_t id, const std::string& displayName, const std::string& bio,
                                   const std::string& avatarColor, const std::string& updatedAt) {
  db_.run("UPDATE users SET display_name = ?, bio = ?, avatar_color = ?, updated_at = ? WHERE id = ?",
          {displayName, bio, avatarColor, updatedAt, id});
}

void UserRepository::updatePasswordHash(std::int64_t id, const std::string& passwordHash, const std::string& updatedAt) {
  db_.run("UPDATE users SET password_hash = ?, updated_at = ? WHERE id = ?", {passwordHash, updatedAt, id});
}

}  // namespace v0blox

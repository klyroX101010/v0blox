#pragma once

#include <optional>
#include <string>

#include "v0blox/db/database.hpp"
#include "v0blox/users/user.hpp"

namespace v0blox {

struct NewUser {
  std::string username;
  std::string email;
  std::string displayName;
  std::string passwordHash;
  std::string role = "member";
};

class UserRepository {
 public:
  explicit UserRepository(db::Database& db) : db_(db) {}

  std::optional<UserRecord> findById(std::int64_t id);
  // Case-insensitive lookups.
  std::optional<UserRecord> findByUsername(const std::string& username);
  std::optional<UserRecord> findByEmail(const std::string& email);

  // Inserts a user and returns the new id. Throws ApiError(409) when username or email is taken.
  std::int64_t create(const NewUser& user);

  void updateProfile(std::int64_t id, const std::string& displayName, const std::string& bio,
                     const std::string& avatarColor, const std::string& updatedAt);
  void updatePasswordHash(std::int64_t id, const std::string& passwordHash, const std::string& updatedAt);

 private:
  static UserRecord mapRow(const db::Row& row);
  db::Database& db_;
};

}  // namespace v0blox

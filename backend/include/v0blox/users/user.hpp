#pragma once

#include <nlohmann/json.hpp>
#include <cstdint>
#include <string>

namespace v0blox {

// Full user record as stored in the database. Never sent to clients directly:
// password_hash and email are private.
struct UserRecord {
  std::int64_t id = 0;
  std::string username;
  std::string email;
  std::string displayName;
  std::string bio;
  std::string avatarColor;
  std::string passwordHash;
  std::string role;
  std::string status;
  std::string createdAt;
  std::string updatedAt;
};

// Safe, public representation of a user returned by the API.
struct PublicUser {
  std::int64_t id = 0;
  std::string username;
  std::string displayName;
  std::string bio;
  std::string avatarColor;
  std::string role;
  std::string createdAt;

  nlohmann::json toJson() const {
    return {
        {"id", id},         {"username", username},       {"displayName", displayName},
        {"bio", bio},       {"avatarColor", avatarColor}, {"role", role},
        {"createdAt", createdAt},
    };
  }
};

inline PublicUser toPublicUser(const UserRecord& u) {
  return PublicUser{u.id, u.username, u.displayName, u.bio, u.avatarColor, u.role, u.createdAt};
}

}  // namespace v0blox

#pragma once

#include <nlohmann/json.hpp>
#include <cstdint>
#include <string>

#include "v0blox/audit/audit_log.hpp"
#include "v0blox/db/database.hpp"
#include "v0blox/users/user.hpp"
#include "v0blox/users/user_repository.hpp"

namespace v0blox {

// Profile reads and self-service profile updates.
class UserService {
 public:
  UserService(db::Database& db, UserRepository& users, AuditLog& audit) : db_(db), users_(users), audit_(audit) {}

  // Public profile by username. Throws ApiError(404) when not found.
  PublicUser getByUsername(const std::string& username);

  // patch: subset of { displayName?, bio?, avatarColor? }. Unknown fields are rejected.
  PublicUser updateOwnProfile(std::int64_t userId, const nlohmann::json& patch, const std::string& ip);

 private:
  db::Database& db_;
  UserRepository& users_;
  AuditLog& audit_;
};

}  // namespace v0blox

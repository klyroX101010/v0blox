#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "v0blox/db/database.hpp"

namespace v0blox {

// Append-only record of security-relevant actions (registrations, logins, profile changes, ...).
class AuditLog {
 public:
  explicit AuditLog(db::Database& db) : db_(db) {}

  void record(std::optional<std::int64_t> actorUserId, const std::string& action, const std::string& target,
              const std::string& ip, const nlohmann::json& metadata = nlohmann::json::object());

 private:
  db::Database& db_;
};

}  // namespace v0blox

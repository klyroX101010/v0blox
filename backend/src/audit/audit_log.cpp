#include "v0blox/audit/audit_log.hpp"

#include "v0blox/core/util.hpp"

namespace v0blox {

void AuditLog::record(std::optional<std::int64_t> actorUserId, const std::string& action, const std::string& target,
                      const std::string& ip, const nlohmann::json& metadata) {
  db_.insert("INSERT INTO audit_log (actor_user_id, action, target, ip, metadata, created_at) VALUES (?, ?, ?, ?, ?, ?)",
             {actorUserId ? db::Param(*actorUserId) : db::Param(nullptr), action, target, ip, metadata.dump(),
              util::formatIso8601(util::nowUnixSeconds())});
}

}  // namespace v0blox

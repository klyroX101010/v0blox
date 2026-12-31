#include "v0blox/users/user_service.hpp"

#include <cctype>

#include "v0blox/core/error.hpp"
#include "v0blox/core/json_body.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/core/validation.hpp"

namespace v0blox {

PublicUser UserService::getByUsername(const std::string& username) {
  auto user = users_.findByUsername(username);
  if (!user || user->status == "banned") throw ApiError::notFound("User not found.");
  return toPublicUser(*user);
}

PublicUser UserService::updateOwnProfile(std::int64_t userId, const nlohmann::json& patch, const std::string& ip) {
  const nlohmann::json& object = json_body::requireObject(patch);

  validation::FieldErrors errors;
  for (const auto& [key, value] : object.items()) {
    if (key != "displayName" && key != "bio" && key != "avatarColor") {
      errors.add(key, "Unknown field.");
    }
  }

  auto displayName = json_body::stringField(object, "displayName", errors);
  auto bio = json_body::stringField(object, "bio", errors);
  auto avatarColor = json_body::stringField(object, "avatarColor", errors);

  if (displayName) {
    *displayName = util::trim(*displayName);
    if (auto error = validation::displayName(*displayName)) errors.add("displayName", *error);
  }
  if (bio) {
    if (auto error = validation::bio(*bio)) errors.add("bio", *error);
  }
  if (avatarColor) {
    if (auto error = validation::avatarColor(*avatarColor)) {
      errors.add("avatarColor", *error);
    } else {
      for (char& c : *avatarColor) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
  }
  if (!errors.empty()) throw ApiError::validation(errors.toJson());

  auto current = users_.findById(userId);
  if (!current) throw ApiError::notFound("User not found.");

  UserRecord updated = *current;
  if (displayName) updated.displayName = *displayName;
  if (bio) updated.bio = *bio;
  if (avatarColor) updated.avatarColor = *avatarColor;
  updated.updatedAt = util::formatIso8601(util::nowUnixSeconds());

  db_.transaction([&] {
    users_.updateProfile(updated.id, updated.displayName, updated.bio, updated.avatarColor, updated.updatedAt);
    nlohmann::json changed = nlohmann::json::array();
    if (displayName) changed.push_back("displayName");
    if (bio) changed.push_back("bio");
    if (avatarColor) changed.push_back("avatarColor");
    audit_.record(updated.id, "user.profile_updated", updated.username, ip, {{"fields", changed}});
  });

  return toPublicUser(updated);
}

}  // namespace v0blox

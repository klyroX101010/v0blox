#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace v0blox::validation {

// Each validator returns an empty optional when the value is valid,
// or a human-readable message describing the problem.

// Usernames: 3-20 chars, start with a letter, then letters, digits or underscore.
std::optional<std::string> username(std::string_view value);
std::optional<std::string> email(std::string_view value);
// Passwords: 8-128 characters, must not start or end with whitespace.
std::optional<std::string> password(std::string_view value);
// Display name: 1-40 chars after trimming, no control characters.
std::optional<std::string> displayName(std::string_view value);
// Bio: 0-300 chars, no control characters other than newline/tab.
std::optional<std::string> bio(std::string_view value);
// Avatar colour: hex "#RRGGBB".
std::optional<std::string> avatarColor(std::string_view value);

// Collects per-field error messages for the API "fields" payload.
class FieldErrors {
 public:
  // Keeps the first error reported for a field.
  void add(const std::string& field, const std::string& message) {
    if (!fields_.contains(field)) fields_[field] = message;
  }
  bool empty() const { return fields_.empty(); }
  nlohmann::json toJson() const { return fields_; }

 private:
  nlohmann::json fields_ = nlohmann::json::object();
};

}  // namespace v0blox::validation

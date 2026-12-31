#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "v0blox/core/error.hpp"
#include "v0blox/core/validation.hpp"

namespace v0blox::json_body {

// Ensures the request body is a JSON object, otherwise throws ApiError(400).
inline const nlohmann::json& requireObject(const nlohmann::json& body) {
  if (!body.is_object()) {
    throw ApiError::badRequest("invalid_body", "Request body must be a JSON object.");
  }
  return body;
}

// Reads an optional string field. Returns nullopt when absent; records a field
// error when the field exists with a non-string value.
inline std::optional<std::string> stringField(const nlohmann::json& object, const char* key,
                                              validation::FieldErrors& errors) {
  const auto it = object.find(key);
  if (it == object.end() || it->is_null()) return std::nullopt;
  if (!it->is_string()) {
    errors.add(key, "Must be text.");
    return std::nullopt;
  }
  return it->get<std::string>();
}

}  // namespace v0blox::json_body

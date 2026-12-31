#pragma once

#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <utility>

namespace v0blox {

// An error that maps directly to an HTTP JSON error response.
// The API shape is: { "error": { "code", "message", "fields"? } }
class ApiError : public std::runtime_error {
 public:
  ApiError(int status, std::string code, const std::string& message, nlohmann::json fields = nullptr)
      : std::runtime_error(message), status_(status), code_(std::move(code)), fields_(std::move(fields)) {}

  int status() const noexcept { return status_; }
  const std::string& code() const noexcept { return code_; }
  const nlohmann::json& fields() const noexcept { return fields_; }

  nlohmann::json toJson() const {
    nlohmann::json err = {{"code", code_}, {"message", what()}};
    if (!fields_.is_null()) {
      err["fields"] = fields_;
    }
    return {{"error", std::move(err)}};
  }

  static ApiError badRequest(const std::string& code, const std::string& message) {
    return ApiError(400, code, message);
  }
  static ApiError unauthenticated(const std::string& message = "You must be signed in.") {
    return ApiError(401, "unauthenticated", message);
  }
  static ApiError forbidden(const std::string& code, const std::string& message) {
    return ApiError(403, code, message);
  }
  static ApiError notFound(const std::string& message) { return ApiError(404, "not_found", message); }
  static ApiError conflict(const std::string& code, const std::string& message, nlohmann::json fields = nullptr) {
    return ApiError(409, code, message, std::move(fields));
  }
  static ApiError validation(nlohmann::json fields, const std::string& message = "Some fields are invalid.") {
    return ApiError(422, "validation_failed", message, std::move(fields));
  }
  static ApiError tooManyRequests(const std::string& message = "Too many requests. Try again later.") {
    return ApiError(429, "rate_limited", message);
  }
  static ApiError internal() { return ApiError(500, "internal_error", "Something went wrong on our side."); }

 private:
  int status_;
  std::string code_;
  nlohmann::json fields_;
};

}  // namespace v0blox

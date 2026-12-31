#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace v0blox::http {

struct HttpResponse {
  int status = 200;
  std::vector<std::pair<std::string, std::string>> headers;
  std::string body;

  static HttpResponse json(int status, const nlohmann::json& payload);
  static HttpResponse text(int status, std::string contentType, std::string body);
  static HttpResponse noContent();

  void setHeader(std::string_view name, std::string value);   // replaces existing (case-insensitive)
  void appendHeader(std::string_view name, std::string value);  // keeps existing (used for Set-Cookie)
  std::string header(std::string_view name) const;

  // Serializes the response. Adds Content-Length and Connection headers when missing.
  // includeBody=false is used for HEAD requests (Content-Length still describes the body).
  std::string serialize(bool keepAlive, bool includeBody = true) const;

  static const char* reasonPhrase(int status);
};

}  // namespace v0blox::http

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace v0blox::http {

// Parsed HTTP request. All header names are stored lowercased.
struct HttpRequest {
  std::string method;  // uppercase, e.g. "GET"
  std::string target;  // raw request target, e.g. "/api/v1/users/me?x=1"
  std::string path;    // percent-decoded path without query
  std::string query;   // raw query string without '?'
  std::vector<std::pair<std::string, std::string>> headers;
  std::vector<std::pair<std::string, std::string>> cookies;
  std::string body;
  std::string remoteIp;
  std::string version;  // "HTTP/1.1" or "HTTP/1.0"

  std::string header(std::string_view lowerName) const;
  bool hasHeader(std::string_view lowerName) const { return !header(lowerName).empty(); }
  std::optional<std::string> cookie(std::string_view name) const;
  std::optional<std::string> queryParam(std::string_view name) const;  // percent-decoded value
  bool wantsKeepAlive() const;
};

// Parses a request head (request line + headers, without the final CRLFCRLF).
// Returns false and fills errorCode/errorMessage when the head is malformed.
struct HeadParseResult {
  bool ok = false;
  int errorStatus = 400;
  std::string errorCode;
  std::string errorMessage;
  std::size_t contentLength = 0;
};
HeadParseResult parseRequestHead(std::string_view head, HttpRequest& out);

}  // namespace v0blox::http

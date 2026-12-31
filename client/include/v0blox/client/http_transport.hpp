#pragma once

#include <optional>
#include <stdexcept>
#include <string>

namespace v0blox::client::transport {

// Parsed http://host[:port][/base] URL. TLS (https://) is not supported yet.
struct ParsedUrl {
  std::string host;
  std::string port;
  std::string basePath;  // without trailing slash, may be empty
};

// Returns nullopt when the URL is not a valid "http://host[:port][/path]" URL.
std::optional<ParsedUrl> parseBaseUrl(const std::string& baseUrl);

struct RequestOptions {
  std::string method;  // "GET", "POST", "PATCH", ...
  std::string path;    // e.g. "/api/v1/users/me"
  std::string body;    // empty for GET
  std::string contentType;
  std::string bearerToken;  // sent as "Authorization: Bearer <token>" when not empty
};

struct Response {
  int status = 0;
  std::string body;
  std::string sessionToken;  // value of the v0_session cookie from Set-Cookie, if present
};

// Performs one blocking HTTP/1.1 request with a 15 second timeout.
// Throws ApiClient-agnostic transport exceptions: TransportError (declared below).
class TransportError : public std::runtime_error {
 public:
  explicit TransportError(const std::string& message) : std::runtime_error(message) {}
};

Response exchange(const ParsedUrl& url, const RequestOptions& options);

}  // namespace v0blox::client::transport

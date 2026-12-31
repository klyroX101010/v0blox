#include "v0blox/client/api_client.hpp"

#include <asio.hpp>
#include <nlohmann/json.hpp>

#include <cctype>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "v0blox/client/http_transport.hpp"

namespace v0blox::client {

ApiClient::Error::Error(int status, std::string code, const std::string& message,
                        std::map<std::string, std::string> fields)
    : std::runtime_error(message), status_(status), code_(std::move(code)), fields_(std::move(fields)) {}

ApiClient::ApiClient(std::string baseUrl) : baseUrl_(std::move(baseUrl)) {}

void ApiClient::setBaseUrl(std::string baseUrl) { baseUrl_ = std::move(baseUrl); }

bool ApiClient::isValidBaseUrl(const std::string& baseUrl) {
  return transport::parseBaseUrl(baseUrl).has_value();
}

namespace {

User parseUser(const nlohmann::json& json) {
  User user;
  user.id = json.value("id", static_cast<std::int64_t>(0));
  user.username = json.value("username", "");
  user.displayName = json.value("displayName", "");
  user.bio = json.value("bio", "");
  user.avatarColor = json.value("avatarColor", "");
  user.role = json.value("role", "");
  user.createdAt = json.value("createdAt", "");
  return user;
}

Session parseSessionJson(const nlohmann::json& json) {
  Session session;
  if (!json.is_object() || !json.contains("user") || !json["user"].is_object()) {
    throw ApiClient::Error(0, "bad_response", "The server sent an unexpected response.");
  }
  session.user = parseUser(json["user"]);
  session.expiresAt = json.value("expiresAt", "");
  return session;
}

}  // namespace

std::string ApiClient::encodePathSegment(const std::string& text) {
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(text.size());
  for (unsigned char c : text) {
    if (std::isalnum(c) != 0 || c == '-' || c == '_' || c == '.' || c == '~') {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(kHex[c >> 4]);
      out.push_back(kHex[c & 0x0F]);
    }
  }
  return out;
}

ApiClient::RawResponse ApiClient::send(const std::string& method, const std::string& path, const std::string& body,
                                       bool withAuth) const {
  const auto url = transport::parseBaseUrl(baseUrl_);
  if (!url) throw Error(0, "invalid_url", "Server URL must look like http://host:port");

  transport::RequestOptions options;
  options.method = method;
  options.path = url->basePath + path;
  options.body = body;
  if (method == "POST" || method == "PATCH" || method == "PUT") options.contentType = "application/json";
  if (withAuth && !token_.empty()) options.bearerToken = token_;

  transport::Response response;
  try {
    response = transport::exchange(*url, options);
  } catch (const transport::TransportError& e) {
    throw Error(0, "network_error", e.what());
  }
  if (response.status >= 200 && response.status < 300) {
    RawResponse raw;
    raw.status = response.status;
    raw.body = std::move(response.body);
    raw.sessionToken = std::move(response.sessionToken);
    return raw;
  }

  // Error path: { "error": { "code", "message", "fields"? } }
  int status = response.status;
  std::string code = "http_error";
  std::string message = "The server answered with status " + std::to_string(status) + ".";
  std::map<std::string, std::string> fields;
  const nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
  if (!parsed.is_discarded() && parsed.is_object() && parsed.contains("error") && parsed["error"].is_object()) {
    const nlohmann::json& err = parsed["error"];
    if (err.contains("code") && err["code"].is_string()) code = err["code"].get<std::string>();
    if (err.contains("message") && err["message"].is_string()) message = err["message"].get<std::string>();
    if (err.contains("fields") && err["fields"].is_object()) {
      for (const auto& [key, value] : err["fields"].items()) {
        if (value.is_string()) fields[key] = value.get<std::string>();
      }
    }
  }
  throw Error(status, code, message, fields);
}

Session ApiClient::adoptSession(const RawResponse& response) {
  if (response.sessionToken.empty()) {
    throw Error(0, "bad_response", "The server signed you in but returned no session token.");
  }
  const nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
  if (parsed.is_discarded()) throw Error(0, "bad_response", "The server sent an unexpected response.");
  Session session = parseSessionJson(parsed);
  token_ = response.sessionToken;
  return session;
}

Session ApiClient::registerAccount(const std::string& username, const std::string& email, const std::string& password,
                                   const std::string& displayName) {
  nlohmann::json body = {{"username", username}, {"email", email}, {"password", password}};
  if (!displayName.empty()) body["displayName"] = displayName;
  return adoptSession(send("POST", "/api/v1/auth/register", body.dump(), false));
}

Session ApiClient::login(const std::string& login, const std::string& password) {
  const nlohmann::json body = {{"login", login}, {"password", password}};
  return adoptSession(send("POST", "/api/v1/auth/login", body.dump(), false));
}

void ApiClient::logout() {
  if (!token_.empty()) {
    try {
      send("POST", "/api/v1/auth/logout", "{}", true);
    } catch (const Error&) {
      // Signing out locally must work even when the server cannot be reached.
    }
  }
  clearSession();
}

Session ApiClient::fetchSession() const {
  const RawResponse response = send("GET", "/api/v1/auth/session", "", true);
  const nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
  if (parsed.is_discarded()) throw Error(0, "bad_response", "The server sent an unexpected response.");
  return parseSessionJson(parsed);
}

User ApiClient::getMe() const {
  const RawResponse response = send("GET", "/api/v1/users/me", "", true);
  const nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object() || !parsed.contains("user")) {
    throw Error(0, "bad_response", "The server sent an unexpected response.");
  }
  return parseUser(parsed["user"]);
}

User ApiClient::updateProfile(const std::optional<std::string>& displayName, const std::optional<std::string>& bio,
                              const std::optional<std::string>& avatarColor) {
  nlohmann::json body = nlohmann::json::object();
  if (displayName) body["displayName"] = *displayName;
  if (bio) body["bio"] = *bio;
  if (avatarColor) body["avatarColor"] = *avatarColor;
  const RawResponse response = send("PATCH", "/api/v1/users/me", body.dump(), true);
  const nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object() || !parsed.contains("user")) {
    throw Error(0, "bad_response", "The server sent an unexpected response.");
  }
  return parseUser(parsed["user"]);
}

User ApiClient::publicProfile(const std::string& username) const {
  const RawResponse response = send("GET", "/api/v1/users/" + encodePathSegment(username), "", false);
  const nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object() || !parsed.contains("user")) {
    throw Error(0, "bad_response", "The server sent an unexpected response.");
  }
  return parseUser(parsed["user"]);
}

}  // namespace v0blox::client

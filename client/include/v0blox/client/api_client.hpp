#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

namespace v0blox::client {

// Public user data returned by the v0blox API.
struct User {
  std::int64_t id = 0;
  std::string username;
  std::string displayName;
  std::string bio;
  std::string avatarColor;
  std::string role;
  std::string createdAt;
};

// A signed-in session: the user and the session expiry timestamp (UTC ISO-8601).
struct Session {
  User user;
  std::string expiresAt;
};

// Blocking API client for the v0blox backend. Uses plain HTTP/1.1 over TCP (http:// only).
// Platform-neutral C++ (Asio), so it is shared by the Windows GUI and the Linux tests.
class ApiClient {
 public:
  // Failure from the API or the network. status == 0 means the server was not reachable.
  class Error : public std::runtime_error {
   public:
    Error(int status, std::string code, const std::string& message, std::map<std::string, std::string> fields = {});
    int status() const { return status_; }
    const std::string& code() const { return code_; }
    const std::map<std::string, std::string>& fields() const { return fields_; }

   private:
    int status_;
    std::string code_;
    std::map<std::string, std::string> fields_;
  };

  // baseUrl: e.g. "http://127.0.0.1:8080" (no trailing slash needed).
  explicit ApiClient(std::string baseUrl = "http://127.0.0.1:8080");

  static bool isValidBaseUrl(const std::string& baseUrl);

  void setBaseUrl(std::string baseUrl);
  const std::string& baseUrl() const { return baseUrl_; }

  bool signedIn() const { return !token_.empty(); }
  const std::string& token() const { return token_; }
  // Drops the local session without calling the server.
  void clearSession() { token_.clear(); }

  // POST /api/v1/auth/register. displayName may be empty (server defaults it to the username).
  Session registerAccount(const std::string& username, const std::string& email, const std::string& password,
                          const std::string& displayName);

  // POST /api/v1/auth/login. "login" is a username or an email address.
  Session login(const std::string& login, const std::string& password);

  // POST /api/v1/auth/logout. Clears the local session even when the server is unreachable.
  void logout();

  // GET /api/v1/auth/session (needs a session token).
  Session fetchSession() const;

  // GET /api/v1/users/me (needs a session token).
  User getMe() const;

  // PATCH /api/v1/users/me. Only the provided fields are sent.
  User updateProfile(const std::optional<std::string>& displayName, const std::optional<std::string>& bio,
                     const std::optional<std::string>& avatarColor);

  // GET /api/v1/users/:username (public).
  User publicProfile(const std::string& username) const;

 private:
  struct RawResponse {
    int status = 0;
    std::string body;
    std::string sessionToken;
  };

  RawResponse send(const std::string& method, const std::string& path, const std::string& body, bool withAuth) const;
  Session adoptSession(const RawResponse& response);
  static std::string encodePathSegment(const std::string& text);

  std::string baseUrl_;
  std::string token_;
};

}  // namespace v0blox::client

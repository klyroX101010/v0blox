#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace v0blox::util {

std::string toLower(std::string_view value);
std::string trim(std::string_view value);
bool startsWith(std::string_view value, std::string_view prefix);
bool endsWith(std::string_view value, std::string_view suffix);
std::string replaceAll(std::string value, std::string_view from, std::string_view to);

// URL percent-decoding ("+" is kept as-is; paths use %20 for spaces).
std::optional<std::string> urlDecode(std::string_view input);

// Base64url (RFC 4648 §5) without padding.
std::string base64UrlEncode(std::span<const std::uint8_t> bytes);
std::optional<std::string> base64UrlDecode(std::string_view input);

// Cryptographically secure random bytes. Throws std::runtime_error on failure.
void fillRandom(std::uint8_t* out, std::size_t length);
std::string randomToken(std::size_t numBytes = 32);  // base64url of N random bytes

// BLAKE2b-256 hex digest. Used to store session tokens and other secrets at rest.
std::string blake2b256Hex(std::string_view data);

// Constant-time comparison for secrets of equal length.
bool constantTimeEquals(std::string_view a, std::string_view b);

// Time helpers (UTC).
std::int64_t nowUnixSeconds();
std::string formatIso8601(std::int64_t unixSeconds);
std::int64_t parseIso8601(std::string_view iso);  // throws std::runtime_error on bad input

// Parses an unsigned integer from a string. Returns nullopt on any invalid input.
std::optional<std::int64_t> parseInt64(std::string_view value);
std::optional<std::uint64_t> parseUInt64(std::string_view value);

// Escapes text for safe use in HTML (defence in depth; API returns JSON only).
std::string escapeHtml(std::string_view value);

}  // namespace v0blox::util

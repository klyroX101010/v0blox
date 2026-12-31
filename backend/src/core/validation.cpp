#include "v0blox/core/validation.hpp"

#include <cctype>

namespace v0blox::validation {

namespace {
bool isAsciiLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isAsciiDigit(char c) { return c >= '0' && c <= '9'; }
bool hasControlChar(std::string_view value, bool allowNewlineAndTab) {
  for (unsigned char c : value) {
    if (c < 0x20 || c == 0x7F) {
      if (allowNewlineAndTab && (c == '\n' || c == '\t')) continue;
      return true;
    }
  }
  return false;
}
}  // namespace

std::optional<std::string> username(std::string_view value) {
  if (value.size() < 3 || value.size() > 20) return "Username must be 3 to 20 characters long.";
  if (!isAsciiLetter(value[0])) return "Username must start with a letter.";
  for (char c : value) {
    if (!isAsciiLetter(c) && !isAsciiDigit(c) && c != '_') {
      return "Username can only contain letters, digits and underscores.";
    }
  }
  return std::nullopt;
}

std::optional<std::string> email(std::string_view value) {
  if (value.empty() || value.size() > 254) return "Enter a valid email address.";
  const auto at = value.find('@');
  if (at == std::string_view::npos || at == 0 || at + 1 >= value.size()) return "Enter a valid email address.";
  if (value.find('@', at + 1) != std::string_view::npos) return "Enter a valid email address.";
  const auto domain = value.substr(at + 1);
  if (domain.size() > 253 || domain.front() == '.' || domain.back() == '.') return "Enter a valid email address.";
  if (domain.find("..") != std::string_view::npos) return "Enter a valid email address.";
  if (domain.find('.') == std::string_view::npos) return "Enter a valid email address.";
  for (char c : value) {
    if (std::isspace(static_cast<unsigned char>(c)) != 0) return "Enter a valid email address.";
    if (static_cast<unsigned char>(c) < 0x21 || static_cast<unsigned char>(c) > 0x7E) return "Enter a valid email address.";
  }
  for (char c : domain) {
    if (!isAsciiLetter(c) && !isAsciiDigit(c) && c != '-' && c != '.') return "Enter a valid email address.";
  }
  return std::nullopt;
}

std::optional<std::string> password(std::string_view value) {
  if (value.size() < 8) return "Password must be at least 8 characters long.";
  if (value.size() > 128) return "Password must be at most 128 characters long.";
  if (std::isspace(static_cast<unsigned char>(value.front())) || std::isspace(static_cast<unsigned char>(value.back()))) {
    return "Password must not start or end with a space.";
  }
  return std::nullopt;
}

std::optional<std::string> displayName(std::string_view value) {
  std::string trimmed(value);
  std::size_t b = 0;
  while (b < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[b]))) ++b;
  std::size_t e = trimmed.size();
  while (e > b && std::isspace(static_cast<unsigned char>(trimmed[e - 1]))) --e;
  const std::size_t len = e - b;
  if (len < 1) return "Display name must be at least 1 character long.";
  if (len > 40) return "Display name must be at most 40 characters long.";
  if (hasControlChar(trimmed, false)) return "Display name must not contain control characters.";
  return std::nullopt;
}

std::optional<std::string> bio(std::string_view value) {
  if (value.size() > 300) return "Bio must be at most 300 characters long.";
  if (hasControlChar(value, true)) return "Bio must not contain control characters.";
  return std::nullopt;
}

std::optional<std::string> avatarColor(std::string_view value) {
  if (value.size() != 7 || value[0] != '#') return "Avatar colour must be a hex colour like #6366F1.";
  for (std::size_t i = 1; i < 7; ++i) {
    char c = value[i];
    const bool hex = isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    if (!hex) return "Avatar colour must be a hex colour like #6366F1.";
  }
  return std::nullopt;
}

}  // namespace v0blox::validation

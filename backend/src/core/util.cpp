#include "v0blox/core/util.hpp"

#include <blake2/blake2.h>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <sys/random.h>
#endif

#include <array>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <limits>
#include <stdexcept>
#include <vector>

namespace v0blox::util {

std::string toLower(std::string_view value) {
  std::string out(value);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

std::string trim(std::string_view value) {
  std::size_t begin = 0;
  std::size_t end = value.size();
  auto isSpace = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
  while (begin < end && isSpace(value[begin])) ++begin;
  while (end > begin && isSpace(value[end - 1])) --end;
  return std::string(value.substr(begin, end - begin));
}

bool startsWith(std::string_view value, std::string_view prefix) {
  return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
}

bool endsWith(std::string_view value, std::string_view suffix) {
  return value.size() >= suffix.size() && value.substr(value.size() - suffix.size()) == suffix;
}

std::string replaceAll(std::string value, std::string_view from, std::string_view to) {
  if (from.empty()) return value;
  std::size_t pos = 0;
  while ((pos = value.find(from, pos)) != std::string::npos) {
    value.replace(pos, from.size(), to);
    pos += to.size();
  }
  return value;
}

namespace {
int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
}  // namespace

std::optional<std::string> urlDecode(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (std::size_t i = 0; i < input.size(); ++i) {
    char c = input[i];
    if (c == '%') {
      if (i + 2 >= input.size()) return std::nullopt;
      int hi = hexValue(input[i + 1]);
      int lo = hexValue(input[i + 2]);
      if (hi < 0 || lo < 0) return std::nullopt;
      out.push_back(static_cast<char>((hi << 4) | lo));
      i += 2;
    } else {
      out.push_back(c);
    }
  }
  return out;
}

namespace {
constexpr char kB64UrlAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
int b64UrlValue(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '-') return 62;
  if (c == '_') return 63;
  return -1;
}
}  // namespace

std::string base64UrlEncode(std::span<const std::uint8_t> bytes) {
  std::string out;
  out.reserve(((bytes.size() + 2) / 3) * 4);
  std::size_t i = 0;
  while (i + 3 <= bytes.size()) {
    std::uint32_t n = (static_cast<std::uint32_t>(bytes[i]) << 16) | (static_cast<std::uint32_t>(bytes[i + 1]) << 8) |
                      bytes[i + 2];
    out.push_back(kB64UrlAlphabet[(n >> 18) & 63]);
    out.push_back(kB64UrlAlphabet[(n >> 12) & 63]);
    out.push_back(kB64UrlAlphabet[(n >> 6) & 63]);
    out.push_back(kB64UrlAlphabet[n & 63]);
    i += 3;
  }
  std::size_t remaining = bytes.size() - i;
  if (remaining == 1) {
    std::uint32_t n = static_cast<std::uint32_t>(bytes[i]) << 16;
    out.push_back(kB64UrlAlphabet[(n >> 18) & 63]);
    out.push_back(kB64UrlAlphabet[(n >> 12) & 63]);
  } else if (remaining == 2) {
    std::uint32_t n = (static_cast<std::uint32_t>(bytes[i]) << 16) | (static_cast<std::uint32_t>(bytes[i + 1]) << 8);
    out.push_back(kB64UrlAlphabet[(n >> 18) & 63]);
    out.push_back(kB64UrlAlphabet[(n >> 12) & 63]);
    out.push_back(kB64UrlAlphabet[(n >> 6) & 63]);
  }
  return out;
}

std::optional<std::string> base64UrlDecode(std::string_view input) {
  if (input.size() % 4 == 1) return std::nullopt;
  std::string out;
  out.reserve(input.size() * 3 / 4);
  std::uint32_t buffer = 0;
  int bits = 0;
  for (char ch : input) {
    int value = b64UrlValue(static_cast<unsigned char>(ch));
    if (value < 0) return std::nullopt;
    buffer = (buffer << 6) | static_cast<std::uint32_t>(value);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<char>((buffer >> bits) & 0xFF));
    }
  }
  // Any leftover bits must be zero for a canonical encoding.
  if (bits > 0 && (buffer & ((1u << bits) - 1u)) != 0) return std::nullopt;
  return out;
}

void fillRandom(std::uint8_t* out, std::size_t length) {
#ifdef _WIN32
  // BCryptGenRandom fills the whole buffer in one call (length is well below ULONG_MAX).
  if (length == 0) return;
  const NTSTATUS status = BCryptGenRandom(nullptr, out, static_cast<ULONG>(length), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
  if (status < 0) throw std::runtime_error("BCryptGenRandom failed");
#else
  std::size_t filled = 0;
  while (filled < length) {
    ssize_t n = ::getrandom(out + filled, length - filled, 0);
    if (n < 0) {
      if (errno == EINTR) continue;
      throw std::runtime_error("getrandom failed");
    }
    filled += static_cast<std::size_t>(n);
  }
#endif
}

std::string randomToken(std::size_t numBytes) {
  std::vector<std::uint8_t> bytes(numBytes);
  fillRandom(bytes.data(), bytes.size());
  return base64UrlEncode(bytes);
}

std::string blake2b256Hex(std::string_view data) {
  std::array<std::uint8_t, 32> digest{};
  blake2b_state state;
  if (blake2b_init(&state, digest.size()) != 0) throw std::runtime_error("blake2b_init failed");
  blake2b_update(&state, reinterpret_cast<const std::uint8_t*>(data.data()), data.size());
  blake2b_final(&state, digest.data(), digest.size());
  static constexpr char kHex[] = "0123456789abcdef";
  std::string hex;
  hex.reserve(digest.size() * 2);
  for (std::uint8_t b : digest) {
    hex.push_back(kHex[b >> 4]);
    hex.push_back(kHex[b & 0x0F]);
  }
  return hex;
}

bool constantTimeEquals(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  unsigned char diff = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    diff |= static_cast<unsigned char>(a[i] ^ b[i]);
  }
  return diff == 0;
}

std::int64_t nowUnixSeconds() {
  return static_cast<std::int64_t>(std::time(nullptr));
}

namespace {
// Convert a UTC time_t to broken-down time (portable POSIX / Windows).
void utcTime(std::time_t t, std::tm& tm) {
#ifdef _WIN32
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
}
}  // namespace

std::string formatIso8601(std::int64_t unixSeconds) {
  std::time_t t = static_cast<std::time_t>(unixSeconds);
  std::tm tm{};
  utcTime(t, tm);
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                tm.tm_hour, tm.tm_min, tm.tm_sec);
  return buf;
}

std::int64_t parseIso8601(std::string_view iso) {
  if (iso.size() != 20 || iso[4] != '-' || iso[7] != '-' || iso[10] != 'T' || iso[13] != ':' || iso[16] != ':' ||
      iso[19] != 'Z') {
    throw std::runtime_error("invalid ISO-8601 timestamp");
  }
  auto num = [&](std::size_t pos, std::size_t len) -> int {
    int value = 0;
    for (std::size_t i = pos; i < pos + len; ++i) {
      char c = iso[i];
      if (c < '0' || c > '9') throw std::runtime_error("invalid ISO-8601 timestamp");
      value = value * 10 + (c - '0');
    }
    return value;
  };
  std::tm tm{};
  tm.tm_year = num(0, 4) - 1900;
  tm.tm_mon = num(5, 2) - 1;
  tm.tm_mday = num(8, 2);
  tm.tm_hour = num(11, 2);
  tm.tm_min = num(14, 2);
  tm.tm_sec = num(17, 2);
#ifdef _WIN32
  return static_cast<std::int64_t>(_mkgmtime(&tm));
#else
  return static_cast<std::int64_t>(timegm(&tm));
#endif
}

std::optional<std::int64_t> parseInt64(std::string_view value) {
  if (value.empty()) return std::nullopt;
  std::int64_t out = 0;
  const char* begin = value.data();
  const char* end = value.data() + value.size();
  auto [ptr, ec] = std::from_chars(begin, end, out);
  if (ec != std::errc{} || ptr != end) return std::nullopt;
  return out;
}

std::optional<std::uint64_t> parseUInt64(std::string_view value) {
  if (value.empty()) return std::nullopt;
  std::uint64_t out = 0;
  const char* begin = value.data();
  const char* end = value.data() + value.size();
  auto [ptr, ec] = std::from_chars(begin, end, out);
  if (ec != std::errc{} || ptr != end) return std::nullopt;
  return out;
}

std::string escapeHtml(std::string_view value) {
  std::string out;
  out.reserve(value.size());
  for (char c : value) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out.push_back(c);
    }
  }
  return out;
}

}  // namespace v0blox::util

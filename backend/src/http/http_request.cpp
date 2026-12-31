#include "v0blox/http/http_request.hpp"

#include <algorithm>

#include "v0blox/core/util.hpp"

namespace v0blox::http {

namespace {
constexpr std::size_t kMaxTargetLength = 2048;
constexpr std::size_t kMaxHeaderCount = 100;

bool isTokenChar(unsigned char c) {
  // RFC 9110 tchar
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
  switch (c) {
    case '!': case '#': case '$': case '%': case '&': case '\'': case '*': case '+': case '-': case '.':
    case '^': case '_': case '`': case '|': case '~':
      return true;
    default:
      return false;
  }
}
}  // namespace

std::string HttpRequest::header(std::string_view lowerName) const {
  for (const auto& [name, value] : headers) {
    if (name == lowerName) return value;
  }
  return {};
}

std::optional<std::string> HttpRequest::cookie(std::string_view name) const {
  for (const auto& [key, value] : cookies) {
    if (key == name) return value;
  }
  return std::nullopt;
}

std::optional<std::string> HttpRequest::queryParam(std::string_view name) const {
  if (query.empty()) return std::nullopt;
  std::size_t pos = 0;
  while (pos <= query.size()) {
    std::size_t amp = query.find('&', pos);
    if (amp == std::string::npos) amp = query.size();
    std::string_view pair(query.data() + pos, amp - pos);
    const auto eq = pair.find('=');
    std::string_view rawKey = eq == std::string_view::npos ? pair : pair.substr(0, eq);
    std::string_view rawValue = eq == std::string_view::npos ? std::string_view{} : pair.substr(eq + 1);
    auto key = util::urlDecode(rawKey);
    if (key && *key == name) {
      auto value = util::urlDecode(rawValue);
      if (value) return value;
      return std::nullopt;
    }
    if (amp == query.size()) break;
    pos = amp + 1;
  }
  return std::nullopt;
}

bool HttpRequest::wantsKeepAlive() const {
  const std::string connection = util::toLower(header("connection"));
  if (version == "HTTP/1.0") return connection.find("keep-alive") != std::string::npos;
  return connection.find("close") == std::string::npos;
}

HeadParseResult parseRequestHead(std::string_view head, HttpRequest& out) {
  HeadParseResult result;
  auto fail = [&](int status, const char* code, const char* message) {
    result.ok = false;
    result.errorStatus = status;
    result.errorCode = code;
    result.errorMessage = message;
    return result;
  };

  if (head.empty() || head.size() > 16384) return fail(431, "headers_too_large", "Request headers are too large.");

  const auto lineEnd = head.find("\r\n");
  const std::string_view requestLine = lineEnd == std::string_view::npos ? head : head.substr(0, lineEnd);

  // METHOD SP request-target SP HTTP-version
  const auto sp1 = requestLine.find(' ');
  if (sp1 == std::string_view::npos) return fail(400, "bad_request", "Malformed request line.");
  const auto sp2 = requestLine.find(' ', sp1 + 1);
  if (sp2 == std::string_view::npos) return fail(400, "bad_request", "Malformed request line.");
  if (requestLine.find(' ', sp2 + 1) != std::string_view::npos) return fail(400, "bad_request", "Malformed request line.");

  const std::string_view method = requestLine.substr(0, sp1);
  const std::string_view target = requestLine.substr(sp1 + 1, sp2 - sp1 - 1);
  const std::string_view version = requestLine.substr(sp2 + 1);

  if (method.empty() || method.size() > 16) return fail(400, "bad_request", "Invalid request method.");
  for (char c : method) {
    if (!isTokenChar(static_cast<unsigned char>(c)) || (c >= 'a' && c <= 'z')) {
      return fail(400, "bad_request", "Invalid request method.");
    }
  }
  if (version != "HTTP/1.1" && version != "HTTP/1.0") return fail(505, "http_version_not_supported", "HTTP version not supported.");
  if (target.empty() || target.size() > kMaxTargetLength || target[0] != '/') {
    return fail(400, "bad_request", "Invalid request target.");
  }

  out.method = std::string(method);
  out.version = std::string(version);
  out.target = std::string(target);

  const auto qpos = target.find('?');
  const std::string_view rawPath = qpos == std::string_view::npos ? target : target.substr(0, qpos);
  if (qpos != std::string_view::npos) out.query = std::string(target.substr(qpos + 1));

  auto decodedPath = util::urlDecode(rawPath);
  if (!decodedPath) return fail(400, "bad_request", "Invalid URL encoding.");
  if (decodedPath->find('\0') != std::string::npos || decodedPath->find('\\') != std::string::npos) {
    return fail(400, "bad_request", "Invalid request path.");
  }
  out.path = std::move(*decodedPath);

  // Headers
  std::string_view rest = lineEnd == std::string_view::npos ? std::string_view{} : head.substr(lineEnd + 2);
  std::string cookieHeader;
  while (!rest.empty()) {
    const auto eol = rest.find("\r\n");
    const std::string_view line = eol == std::string_view::npos ? rest : rest.substr(0, eol);
    rest = eol == std::string_view::npos ? std::string_view{} : rest.substr(eol + 2);
    if (line.empty()) continue;
    const auto colon = line.find(':');
    if (colon == std::string_view::npos || colon == 0) return fail(400, "bad_request", "Malformed header.");
    const std::string_view name = line.substr(0, colon);
    for (char c : name) {
      if (!isTokenChar(static_cast<unsigned char>(c))) return fail(400, "bad_request", "Invalid header name.");
    }
    const std::string value = util::trim(line.substr(colon + 1));
    if (out.headers.size() >= kMaxHeaderCount) return fail(431, "headers_too_large", "Too many request headers.");
    const std::string lower = util::toLower(name);
    out.headers.emplace_back(lower, value);
    if (lower == "cookie") {
      if (!cookieHeader.empty()) cookieHeader += "; ";
      cookieHeader += value;
    }
  }

  // Cookies
  if (!cookieHeader.empty()) {
    std::size_t pos = 0;
    while (pos <= cookieHeader.size()) {
      std::size_t semi = cookieHeader.find(';', pos);
      if (semi == std::string::npos) semi = cookieHeader.size();
      const std::string pair = util::trim(std::string_view(cookieHeader).substr(pos, semi - pos));
      const auto eq = pair.find('=');
      if (eq != std::string::npos && eq > 0) {
        const std::string key = util::trim(pair.substr(0, eq));
        std::string value = util::trim(pair.substr(eq + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
        if (out.cookies.size() < 64) out.cookies.emplace_back(key, value);
      }
      if (semi == cookieHeader.size()) break;
      pos = semi + 1;
    }
  }

  if (out.version == "HTTP/1.1" && !out.hasHeader("host")) return fail(400, "bad_request", "Missing Host header.");
  if (out.hasHeader("transfer-encoding")) {
    return fail(501, "not_implemented", "Transfer-Encoding is not supported. Send a Content-Length body.");
  }
  if (out.hasHeader("content-length")) {
    auto parsed = util::parseUInt64(out.header("content-length"));
    if (!parsed) return fail(400, "bad_request", "Invalid Content-Length header.");
    if (*parsed > 16 * 1024 * 1024) return fail(413, "payload_too_large", "Request body is too large.");
    result.contentLength = static_cast<std::size_t>(*parsed);
  }

  result.ok = true;
  return result;
}

}  // namespace v0blox::http

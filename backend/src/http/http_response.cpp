#include "v0blox/http/http_response.hpp"

#include "v0blox/core/logger.hpp"
#include "v0blox/core/util.hpp"

namespace v0blox::http {

HttpResponse HttpResponse::json(int status, const nlohmann::json& payload) {
  HttpResponse res;
  res.status = status;
  res.setHeader("Content-Type", "application/json; charset=utf-8");
  res.body = payload.dump();
  return res;
}

HttpResponse HttpResponse::text(int status, std::string contentType, std::string body) {
  HttpResponse res;
  res.status = status;
  res.setHeader("Content-Type", std::move(contentType));
  res.body = std::move(body);
  return res;
}

HttpResponse HttpResponse::noContent() {
  HttpResponse res;
  res.status = 204;
  return res;
}

void HttpResponse::setHeader(std::string_view name, std::string value) {
  for (auto& [existingName, existingValue] : headers) {
    if (util::toLower(existingName) == util::toLower(name)) {
      existingName = std::string(name);
      existingValue = std::move(value);
      return;
    }
  }
  headers.emplace_back(std::string(name), std::move(value));
}

void HttpResponse::appendHeader(std::string_view name, std::string value) {
  headers.emplace_back(std::string(name), std::move(value));
}

std::string HttpResponse::header(std::string_view name) const {
  for (const auto& [existingName, existingValue] : headers) {
    if (util::toLower(existingName) == util::toLower(name)) return existingValue;
  }
  return {};
}

const char* HttpResponse::reasonPhrase(int status) {
  switch (status) {
    case 200: return "OK";
    case 201: return "Created";
    case 204: return "No Content";
    case 301: return "Moved Permanently";
    case 302: return "Found";
    case 304: return "Not Modified";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Payload Too Large";
    case 415: return "Unsupported Media Type";
    case 422: return "Unprocessable Entity";
    case 429: return "Too Many Requests";
    case 431: return "Request Header Fields Too Large";
    case 500: return "Internal Server Error";
    case 501: return "Not Implemented";
    case 503: return "Service Unavailable";
    case 505: return "HTTP Version Not Supported";
    default: return "Unknown";
  }
}

std::string HttpResponse::serialize(bool keepAlive, bool includeBody) const {
  std::string out;
  out.reserve(256 + (includeBody ? body.size() : 0));
  out += "HTTP/1.1 ";
  out += std::to_string(status);
  out += ' ';
  out += reasonPhrase(status);
  out += "\r\n";

  bool hasDate = false;
  for (const auto& [name, value] : headers) {
    const std::string lower = util::toLower(name);
    if (lower == "content-length" || lower == "connection") continue;
    if (lower == "date") hasDate = true;
    out += name;
    out += ": ";
    out += value;
    out += "\r\n";
  }
  if (!hasDate) {
    out += "Date: ";
    out += std::string(util::formatIso8601(util::nowUnixSeconds()));
    out += "\r\n";
  }
  out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  out += keepAlive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
  // Default security headers, only when the handler did not set its own.
  auto has = [this](std::string_view wanted) {
    for (const auto& [name, value] : headers) {
      if (util::toLower(name) == wanted) return true;
    }
    return false;
  };
  if (!has("x-content-type-options")) out += "X-Content-Type-Options: nosniff\r\n";
  if (!has("referrer-policy")) out += "Referrer-Policy: same-origin\r\n";
  out += "\r\n";
  if (includeBody) out += body;
  return out;
}

}  // namespace v0blox::http

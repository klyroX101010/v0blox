#include "v0blox/client/http_transport.hpp"

#include <asio.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>

namespace v0blox::client::transport {

namespace {

std::string toLowerCopy(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text;
}

std::string trimCopy(const std::string& text) {
  std::size_t begin = 0;
  std::size_t end = text.size();
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  while (begin < end && isSpace(static_cast<unsigned char>(text[begin]))) ++begin;
  while (end > begin && isSpace(static_cast<unsigned char>(text[end - 1]))) --end;
  return text.substr(begin, end - begin);
}

std::string buildRequest(const ParsedUrl& url, const RequestOptions& options) {
  std::string request;
  request.reserve(256 + options.body.size());
  request += options.method + " " + url.basePath + options.path + " HTTP/1.1\r\n";
  request += "Host: " + url.host + ":" + url.port + "\r\n";
  request += "Connection: close\r\n";
  request += "Accept: application/json\r\n";
  request += "User-Agent: v0blox-client\r\n";
  if (!options.bearerToken.empty()) request += "Authorization: Bearer " + options.bearerToken + "\r\n";
  const bool hasBody = !options.body.empty() || options.method == "POST" || options.method == "PATCH" ||
                       options.method == "PUT";
  if (hasBody) {
    if (!options.contentType.empty()) request += "Content-Type: " + options.contentType + "\r\n";
    request += "Content-Length: " + std::to_string(options.body.size()) + "\r\n";
  }
  request += "\r\n";
  if (hasBody) request += options.body;
  return request;
}

// Reads "v0_session=<token>" from a Set-Cookie header value.
std::string extractSessionCookie(const std::string& setCookie) {
  const std::string prefix = "v0_session=";
  if (setCookie.rfind(prefix, 0) != 0) return {};
  const std::size_t end = setCookie.find(';', prefix.size());
  return setCookie.substr(prefix.size(), end == std::string::npos ? std::string::npos : end - prefix.size());
}

}  // namespace

std::optional<ParsedUrl> parseBaseUrl(const std::string& baseUrl) {
  if (baseUrl.rfind("http://", 0) != 0) return std::nullopt;
  std::string rest = baseUrl.substr(7);
  if (rest.empty()) return std::nullopt;

  const std::size_t slash = rest.find('/');
  std::string hostPort = slash == std::string::npos ? rest : rest.substr(0, slash);
  std::string path = slash == std::string::npos ? std::string() : rest.substr(slash);
  while (!path.empty() && path.back() == '/') path.pop_back();
  if (hostPort.empty()) return std::nullopt;
  if (hostPort.front() == '[') return std::nullopt;  // IPv6 literals are not supported

  ParsedUrl url;
  url.basePath = path;
  const std::size_t colon = hostPort.rfind(':');
  if (colon != std::string::npos) {
    url.host = hostPort.substr(0, colon);
    url.port = hostPort.substr(colon + 1);
  } else {
    url.host = hostPort;
    url.port = "80";
  }
  if (url.host.empty() || url.port.empty() || url.port.size() > 5) return std::nullopt;
  for (unsigned char c : url.host) {
    if (std::isalnum(c) == 0 && c != '.' && c != '-' && c != '_') return std::nullopt;
  }
  for (unsigned char c : url.port) {
    if (std::isdigit(c) == 0) return std::nullopt;
  }
  const long portNumber = std::strtol(url.port.c_str(), nullptr, 10);
  if (portNumber < 1 || portNumber > 65535) return std::nullopt;
  return url;
}

Response exchange(const ParsedUrl& url, const RequestOptions& options) {
  asio::io_context io;
  asio::ip::tcp::resolver resolver(io);
  asio::ip::tcp::socket socket(io);
  asio::steady_timer timer(io);

  std::string raw;
  std::error_code failure;
  bool timedOut = false;

  timer.expires_after(std::chrono::seconds(15));
  timer.async_wait([&](const std::error_code& ec) {
    if (!ec) {
      timedOut = true;
      std::error_code ignored;
      socket.close(ignored);
    }
  });

  auto payload = std::make_shared<std::string>(buildRequest(url, options));

  resolver.async_resolve(url.host, url.port, [&](const std::error_code& ec, const asio::ip::tcp::resolver::results_type& results) {
    if (ec) {
      failure = ec;
      timer.cancel();
      return;
    }
    asio::async_connect(socket, results, [&](const std::error_code& connectEc, const asio::ip::tcp::endpoint&) {
      if (connectEc) {
        failure = connectEc;
        timer.cancel();
        return;
      }
      asio::async_write(socket, asio::buffer(*payload), [&, payload](const std::error_code& writeEc, std::size_t) {
        if (writeEc) {
          failure = writeEc;
          timer.cancel();
          return;
        }
        asio::async_read(socket, asio::dynamic_buffer(raw), [&](const std::error_code&, std::size_t) {
          // Called on EOF (normal: server sends Connection: close), error or timeout close.
          timer.cancel();
        });
      });
    });
  });
  io.run();

  if (raw.empty()) {
    if (timedOut) throw TransportError("The server did not answer in time (" + url.host + ":" + url.port + ").");
    const std::string reason = failure ? failure.message() : "connection failed";
    throw TransportError("Cannot reach the server at " + url.host + ":" + url.port + " (" + reason + ").");
  }

  const std::size_t headerEnd = raw.find("\r\n\r\n");
  if (headerEnd == std::string::npos) throw TransportError("The server sent an invalid HTTP response.");

  const std::string head = raw.substr(0, headerEnd);
  Response response;
  response.body = raw.substr(headerEnd + 4);

  // Status line: "HTTP/1.1 200 OK"
  const std::size_t lineEnd = head.find("\r\n");
  const std::string statusLine = head.substr(0, lineEnd);
  const std::size_t firstSpace = statusLine.find(' ');
  if (firstSpace == std::string::npos || statusLine.size() < firstSpace + 4) {
    throw TransportError("The server sent an invalid HTTP status line.");
  }
  const std::string statusText = statusLine.substr(firstSpace + 1, 3);
  if (!std::isdigit(static_cast<unsigned char>(statusText[0])) || !std::isdigit(static_cast<unsigned char>(statusText[1])) ||
      !std::isdigit(static_cast<unsigned char>(statusText[2]))) {
    throw TransportError("The server sent an invalid HTTP status code.");
  }
  response.status = std::stoi(statusText);

  // Headers
  if (lineEnd != std::string::npos) {
    std::size_t pos = lineEnd + 2;
    while (pos < head.size()) {
      std::size_t next = head.find("\r\n", pos);
      if (next == std::string::npos) next = head.size();
      const std::string line = head.substr(pos, next - pos);
      const std::size_t colon = line.find(':');
      if (colon != std::string::npos) {
        const std::string name = toLowerCopy(trimCopy(line.substr(0, colon)));
        const std::string value = trimCopy(line.substr(colon + 1));
        if (name == "set-cookie") {
          const std::string token = extractSessionCookie(value);
          if (!token.empty()) response.sessionToken = token;
        }
      }
      pos = next + 2;
    }
  }
  return response;
}

}  // namespace v0blox::client::transport

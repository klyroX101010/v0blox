#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "v0blox/core/config.hpp"
#include "v0blox/http/http_request.hpp"
#include "v0blox/http/http_response.hpp"

namespace v0blox::http {

using RequestHandler = std::function<HttpResponse(const HttpRequest&)>;

// Asynchronous HTTP/1.1 server on standalone Asio.
// Network I/O runs on one event-loop thread; request handlers run on a worker pool.
// Supports keep-alive, Content-Length bodies, HEAD, and bounded request sizes/timeouts.
class HttpServer {
 public:
  struct Impl;  // internal

  HttpServer(const Config& config, RequestHandler handler);
  ~HttpServer();

  HttpServer(const HttpServer&) = delete;
  HttpServer& operator=(const HttpServer&) = delete;

  // Binds the listening socket and starts accepting connections. Throws std::runtime_error on failure.
  void start();
  // Stops accepting, waits for in-flight handlers, closes the event loop. Idempotent.
  void stop();

  // Actual bound port (useful when config.port == 0).
  std::uint16_t port() const;
  std::string boundAddress() const;

 private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace v0blox::http

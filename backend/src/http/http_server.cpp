#include "v0blox/http/http_server.hpp"

#include <asio.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

#include "v0blox/core/logger.hpp"
#include "v0blox/core/thread_pool.hpp"

namespace v0blox::http {

namespace asio_ns = ::asio;

struct HttpServer::Impl {
  Config config;
  RequestHandler handler;
  asio_ns::io_context io;
  asio_ns::ip::tcp::acceptor acceptor;
  std::unique_ptr<ThreadPool> pool;
  std::thread ioThread;
  std::atomic<bool> stopped{false};
  bool started = false;

  Impl(const Config& cfg, RequestHandler h) : config(cfg), handler(std::move(h)), acceptor(io) {}

  void doAccept();
  void dispatch(const HttpRequest& request, std::function<void(HttpResponse)> onDone);
};

namespace {

class HttpConnection : public std::enable_shared_from_this<HttpConnection> {
 public:
  HttpConnection(asio_ns::ip::tcp::socket socket, HttpServer::Impl& server)
      : socket_(std::move(socket)), timer_(socket_.get_executor()), server_(server) {
    std::error_code ec;
    const auto endpoint = socket_.remote_endpoint(ec);
    remoteIp_ = ec ? std::string() : endpoint.address().to_string();
  }

  void start() { startRead(); }

 private:
  void armTimer() {
    timer_.expires_after(std::chrono::seconds(server_.config.requestTimeoutSeconds));
    auto self = shared_from_this();
    timer_.async_wait([self](const std::error_code& ec) {
      if (!ec) self->close();
    });
  }

  void startRead() {
    armTimer();
    auto self = shared_from_this();
    asio_ns::async_read_until(socket_, buffer_, "\r\n\r\n",
                              [self](const std::error_code& ec, std::size_t n) { self->onHead(ec, n); });
  }

  void close() {
    timer_.cancel();
    std::error_code ec;
    socket_.shutdown(asio_ns::ip::tcp::socket::shutdown_both, ec);
    socket_.close(ec);
  }

  // Error path during request parsing: answer once, then close the connection.
  void sendParseError(int status, const std::string& code, const std::string& message) {
    HttpResponse res = HttpResponse::json(status, {{"error", {{"code", code}, {"message", message}}}});
    res.appendHeader("Connection", "close");
    auto payload = std::make_shared<std::string>(res.serialize(false, true));
    auto self = shared_from_this();
    asio_ns::async_write(socket_, asio_ns::buffer(*payload),
                         [self, payload](const std::error_code&, std::size_t) { self->close(); });
  }

  void onHead(const std::error_code& ec, std::size_t n) {
    if (ec) {
      close();
      return;
    }
    timer_.cancel();
    std::string head(asio_ns::buffers_begin(buffer_.data()), asio_ns::buffers_begin(buffer_.data()) + n);
    buffer_.consume(n);
    if (head.size() >= 4 && head.compare(head.size() - 4, 4, "\r\n\r\n") == 0) head.resize(head.size() - 4);

    HttpRequest request;
    request.remoteIp = remoteIp_;
    const HeadParseResult parsed = parseRequestHead(head, request);
    if (!parsed.ok) {
      sendParseError(parsed.errorStatus, parsed.errorCode, parsed.errorMessage);
      return;
    }
    if (parsed.contentLength > server_.config.maxBodyBytes) {
      sendParseError(413, "payload_too_large", "Request body is too large.");
      return;
    }

    request_ = std::move(request);
    contentLength_ = parsed.contentLength;
    if (contentLength_ == 0) {
      finishRequest();
      return;
    }

    const std::size_t already = buffer_.size();
    if (already >= contentLength_) {
      request_.body.assign(asio_ns::buffers_begin(buffer_.data()),
                           asio_ns::buffers_begin(buffer_.data()) + contentLength_);
      buffer_.consume(contentLength_);
      finishRequest();
      return;
    }

    // Part of the body arrived with the headers; read the rest.
    request_.body.resize(contentLength_);
    if (already > 0) {
      std::copy(asio_ns::buffers_begin(buffer_.data()), asio_ns::buffers_begin(buffer_.data()) + already,
                request_.body.begin());
      buffer_.consume(already);
    }
    armTimer();
    auto self = shared_from_this();
    asio_ns::async_read(socket_, asio_ns::buffer(request_.body.data() + already, contentLength_ - already),
                        [self](const std::error_code& readEc, std::size_t) {
                          if (readEc) {
                            self->close();
                            return;
                          }
                          self->timer_.cancel();
                          self->finishRequest();
                        });
  }

  void finishRequest() {
    method_ = request_.method;
    keepAlive_ = request_.wantsKeepAlive();
    const HttpRequest request = std::move(request_);
    request_ = HttpRequest{};
    contentLength_ = 0;
    auto self = shared_from_this();
    server_.dispatch(request, [self](HttpResponse response) { self->sendResponse(std::move(response)); });
  }

  void sendResponse(HttpResponse response) {
    const bool includeBody = method_ != "HEAD";
    auto payload = std::make_shared<std::string>(response.serialize(keepAlive_, includeBody));
    armTimer();
    auto self = shared_from_this();
    asio_ns::async_write(socket_, asio_ns::buffer(*payload),
                         [self, payload](const std::error_code& ec, std::size_t) {
                           if (ec) {
                             self->close();
                             return;
                           }
                           self->timer_.cancel();
                           if (!self->keepAlive_) {
                             self->close();
                             return;
                           }
                           self->method_.clear();
                           self->keepAlive_ = false;
                           self->startRead();
                         });
  }

  asio_ns::ip::tcp::socket socket_;
  asio_ns::steady_timer timer_;
  asio_ns::streambuf buffer_;
  HttpServer::Impl& server_;
  std::string remoteIp_;
  HttpRequest request_;
  std::string method_;
  bool keepAlive_ = false;
  std::size_t contentLength_ = 0;
};

}  // namespace

void HttpServer::Impl::dispatch(const HttpRequest& request, std::function<void(HttpResponse)> onDone) {
  pool->enqueue([this, request, onDone = std::move(onDone)]() {
    HttpResponse response;
    try {
      response = handler(request);
    } catch (const std::exception& e) {
      Logger::error("request handler threw", {{"error", logQuote(e.what())}});
      response = HttpResponse::json(
          500, {{"error", {{"code", "internal_error"}, {"message", "Something went wrong on our side."}}}});
    }
    // 204 and 304 responses must not carry a body.
    if (response.status == 204 || response.status == 304) response.body.clear();
    asio_ns::post(io, [onDone = std::move(onDone), response = std::move(response)]() mutable {
      onDone(std::move(response));
    });
  });
}

void HttpServer::Impl::doAccept() {
  acceptor.async_accept([this](const std::error_code& ec, asio_ns::ip::tcp::socket socket) {
    if (ec) {
      if (ec == asio_ns::error::operation_aborted || stopped.load()) return;
      Logger::warn("accept failed", {{"error", logQuote(ec.message())}});
      if (!stopped.load()) doAccept();
      return;
    }
    std::error_code optEc;
    socket.set_option(asio_ns::ip::tcp::no_delay(true), optEc);
    std::make_shared<HttpConnection>(std::move(socket), *this)->start();
    if (!stopped.load()) doAccept();
  });
}

HttpServer::HttpServer(const Config& config, RequestHandler handler)
    : impl_(std::make_unique<Impl>(config, std::move(handler))) {}

HttpServer::~HttpServer() { stop(); }

void HttpServer::start() {
  Impl& impl = *impl_;
  if (impl.started) return;

  asio_ns::ip::tcp::endpoint endpoint(asio_ns::ip::make_address(impl.config.host), impl.config.port);
  std::error_code ec;
  impl.acceptor.open(endpoint.protocol(), ec);
  if (!ec) impl.acceptor.set_option(asio_ns::socket_base::reuse_address(true), ec);
  if (!ec) impl.acceptor.bind(endpoint, ec);
  if (!ec) impl.acceptor.listen(asio_ns::socket_base::max_listen_connections, ec);
  if (ec) {
    throw std::runtime_error("failed to listen on " + impl.config.host + ":" + std::to_string(impl.config.port) + ": " +
                             ec.message());
  }

  std::size_t workers = 0;
  if (impl.config.workerThreads > 0) {
    workers = static_cast<std::size_t>(impl.config.workerThreads);
  } else {
    workers = std::clamp<std::size_t>(std::thread::hardware_concurrency(), 2, 4);
  }
  impl.pool = std::make_unique<ThreadPool>(workers);
  impl.started = true;
  impl.stopped.store(false);
  impl.doAccept();
  impl.ioThread = std::thread([&impl] { impl.io.run(); });
}

void HttpServer::stop() {
  if (!impl_) return;
  Impl& impl = *impl_;
  if (!impl.started || impl.stopped.exchange(true)) return;
  std::error_code ec;
  impl.acceptor.close(ec);
  impl.io.stop();
  if (impl.ioThread.joinable()) impl.ioThread.join();
  if (impl.pool) impl.pool->shutdown();
  impl.started = false;
}

std::uint16_t HttpServer::port() const {
  std::error_code ec;
  const auto endpoint = impl_->acceptor.local_endpoint(ec);
  return ec ? 0 : endpoint.port();
}

std::string HttpServer::boundAddress() const {
  std::error_code ec;
  const auto endpoint = impl_->acceptor.local_endpoint(ec);
  if (ec) return impl_->config.host + ":" + std::to_string(impl_->config.port);
  return endpoint.address().to_string() + ":" + std::to_string(endpoint.port());
}

}  // namespace v0blox::http

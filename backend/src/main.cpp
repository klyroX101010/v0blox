#include <asio.hpp>

#include <csignal>
#include <cstdio>
#include <exception>
#include <string>

#include "v0blox/app/app.hpp"
#include "v0blox/core/config.hpp"
#include "v0blox/core/logger.hpp"
#include "v0blox/http/http_server.hpp"

int main() {
  try {
    v0blox::Config config = v0blox::Config::fromEnv();
    v0blox::Logger::init(v0blox::Logger::levelFromString(config.logLevel), "server");

    v0blox::App app(config);
    v0blox::http::HttpServer server(config, [&app](const v0blox::http::HttpRequest& request) {
      return app.handle(request);
    });
    server.start();
    v0blox::Logger::info("v0blox server is listening",
                         {{"address", server.boundAddress()},
                          {"version", V0_VERSION},
                          {"database", v0blox::logQuote(config.dbPath)},
                          {"static", v0blox::logQuote(config.staticDir.empty() ? "(disabled)" : config.staticDir)}});

    // Wait for SIGINT / SIGTERM, then shut down cleanly.
    asio::io_context signalContext;
    asio::signal_set signals(signalContext, SIGINT, SIGTERM);
    signals.async_wait([&](const std::error_code&, int) { signalContext.stop(); });
    signalContext.run();

    v0blox::Logger::info("shutting down");
    server.stop();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "fatal: %s\n", e.what());
    return 1;
  }
}

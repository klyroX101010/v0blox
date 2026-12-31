#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <exception>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <asio.hpp>
#endif

#include "v0blox/app/app.hpp"
#include "v0blox/core/config.hpp"
#include "v0blox/core/logger.hpp"
#include "v0blox/http/http_server.hpp"

namespace {

#ifdef _WIN32
std::atomic<bool> g_stopRequested{false};

BOOL WINAPI consoleCtrlHandler(DWORD type) {
  switch (type) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
    case CTRL_CLOSE_EVENT:
    case CTRL_SHUTDOWN_EVENT:
      g_stopRequested.store(true);
      return TRUE;
    default:
      return FALSE;
  }
}

// Blocks until Ctrl+C, console close or system shutdown on Windows.
void waitForStopSignal() {
  SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);
  while (!g_stopRequested.load()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
  }
}
#else
// Blocks until SIGINT or SIGTERM on POSIX systems.
void waitForStopSignal() {
  asio::io_context signalContext;
  asio::signal_set signals(signalContext, SIGINT, SIGTERM);
  signals.async_wait([&](const std::error_code&, int) { signalContext.stop(); });
  signalContext.run();
}
#endif

}  // namespace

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

    waitForStopSignal();

    v0blox::Logger::info("shutting down");
    server.stop();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "fatal: %s\n", e.what());
    return 1;
  }
}

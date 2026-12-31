#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "v0blox/core/logger.hpp"

// Keep test output quiet: only warnings and errors from the server code are shown.
struct TestLoggerInit {
  TestLoggerInit() { v0blox::Logger::init(v0blox::LogLevel::Error, "tests"); }
};
static TestLoggerInit g_testLoggerInit;

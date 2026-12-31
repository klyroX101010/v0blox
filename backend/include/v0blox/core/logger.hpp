#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace v0blox {

enum class LogLevel { Debug = 0, Info = 1, Warn = 2, Error = 3 };

using LogFields = std::vector<std::pair<std::string_view, std::string>>;

// Minimal structured logger. One line per event, key=value fields, UTC timestamps.
// Thread-safe. Writes to stdout (info/debug) and stderr (warn/error).
class Logger {
 public:
  static void init(LogLevel level, std::string service);
  static LogLevel levelFromString(const std::string& value, LogLevel fallback = LogLevel::Info);

  static void log(LogLevel level, std::string_view message, const LogFields& fields = {});

  static void debug(std::string_view message, const LogFields& fields = {}) { log(LogLevel::Debug, message, fields); }
  static void info(std::string_view message, const LogFields& fields = {}) { log(LogLevel::Info, message, fields); }
  static void warn(std::string_view message, const LogFields& fields = {}) { log(LogLevel::Warn, message, fields); }
  static void error(std::string_view message, const LogFields& fields = {}) { log(LogLevel::Error, message, fields); }

  static bool enabled(LogLevel level);
};

// Convenience macro-free helper: quotes and escapes a value for log output.
std::string logQuote(std::string_view value);

}  // namespace v0blox

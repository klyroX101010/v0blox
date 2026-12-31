#include "v0blox/core/logger.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>

namespace v0blox {

namespace {
std::atomic<int> g_level{static_cast<int>(LogLevel::Info)};
std::mutex g_mutex;
std::string g_service = "v0blox";

const char* levelName(LogLevel level) {
  switch (level) {
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info: return "INFO";
    case LogLevel::Warn: return "WARN";
    case LogLevel::Error: return "ERROR";
  }
  return "INFO";
}

std::string utcTimestamp() {
  using namespace std::chrono;
  const auto now = system_clock::now();
  const auto secs = time_point_cast<seconds>(now);
  const auto millis = duration_cast<milliseconds>(now - secs).count();
  std::time_t t = system_clock::to_time_t(now);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  char buf[80];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", tm.tm_year + 1900, tm.tm_mon + 1,
                tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, static_cast<int>(millis));
  return buf;
}
}  // namespace

void Logger::init(LogLevel level, std::string service) {
  g_level.store(static_cast<int>(level));
  std::lock_guard<std::mutex> lock(g_mutex);
  g_service = std::move(service);
}

LogLevel Logger::levelFromString(const std::string& value, LogLevel fallback) {
  if (value == "debug") return LogLevel::Debug;
  if (value == "info") return LogLevel::Info;
  if (value == "warn" || value == "warning") return LogLevel::Warn;
  if (value == "error") return LogLevel::Error;
  return fallback;
}

bool Logger::enabled(LogLevel level) { return static_cast<int>(level) >= g_level.load(); }

std::string logQuote(std::string_view value) {
  std::string out;
  out.reserve(value.size() + 2);
  out.push_back('"');
  for (char c : value) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\x%02x", static_cast<unsigned char>(c));
          out += buf;
        } else {
          out.push_back(c);
        }
    }
  }
  out.push_back('"');
  return out;
}

void Logger::log(LogLevel level, std::string_view message, const LogFields& fields) {
  if (!enabled(level)) return;
  std::string line;
  line.reserve(160 + message.size());
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    line += utcTimestamp();
    line += ' ';
    line += levelName(level);
    line += " [";
    line += g_service;
    line += "] ";
    line += message;
    for (const auto& [key, value] : fields) {
      line += ' ';
      line += key;
      line += '=';
      line += value;  // callers pass pre-quoted values for free-form text
    }
    line += '\n';
    // Single fwrite keeps lines intact when stdout is shared by threads.
    std::fwrite(line.data(), 1, line.size(), level >= LogLevel::Warn ? stderr : stdout);
    std::fflush(level >= LogLevel::Warn ? stderr : stdout);
  }
}

}  // namespace v0blox

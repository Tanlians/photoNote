#include "platform/logging/logger.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>
#include <string_view>

#include "platform/logging/redaction.h"

namespace imagenote {
namespace {

const char* LevelName(LogLevel level) {
  switch (level) {
    case LogLevel::kDebug:
      return "debug";
    case LogLevel::kInfo:
      return "info";
    case LogLevel::kWarn:
      return "warn";
    case LogLevel::kError:
      return "error";
  }
  return "unknown";
}

std::string FormatUtcTimestamp(std::chrono::system_clock::time_point now) {
  const auto seconds = std::chrono::time_point_cast<std::chrono::seconds>(now);
  const auto milliseconds =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - seconds).count();

  const std::time_t time = std::chrono::system_clock::to_time_t(seconds);
  std::tm utc{};
  if (::gmtime_r(&time, &utc) == nullptr) {
    return "1970-01-01T00:00:00.000Z";
  }

  char buffer[32];
  const int written = std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
                                    utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour,
                                    utc.tm_min, utc.tm_sec, static_cast<int>(milliseconds));
  if (written < 0) {
    return "1970-01-01T00:00:00.000Z";
  }
  return std::string(buffer);
}

}  // namespace

StructuredLogger::StructuredLogger(LogLevel min_level, ILogSink& sink, IClock& clock)
    : min_level_(min_level), sink_(sink), clock_(clock) {
}

bool StructuredLogger::Enabled(LogLevel level) const {
  return static_cast<int>(level) >= static_cast<int>(min_level_);
}

void StructuredLogger::Log(LogLevel level, std::string_view event,
                           std::initializer_list<LogField> fields) {
  if (!Enabled(level)) {
    return;
  }

  std::string line = FormatUtcTimestamp(clock_.Now());
  line += " level=";
  line += LevelName(level);
  line += " event=";
  line += EscapeLogValue(event);
  for (const LogField& field : fields) {
    line.push_back(' ');
    line += EscapeLogValue(field.key);
    line.push_back('=');
    line += RedactValue(field.key, field.value);
  }

  std::lock_guard<std::mutex> lock(mutex_);
  sink_.Write(line);
}

void StderrSink::Write(std::string_view line) {
  std::string terminated;
  terminated.reserve(line.size() + 1);
  terminated.append(line);
  terminated.push_back('\n');
  std::fwrite(terminated.data(), 1, terminated.size(), stderr);
  std::fflush(stderr);
}

}  // namespace imagenote

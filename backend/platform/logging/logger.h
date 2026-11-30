#ifndef IMAGENOTE_PLATFORM_LOGGING_LOGGER_H_
#define IMAGENOTE_PLATFORM_LOGGING_LOGGER_H_

#include <initializer_list>
#include <mutex>
#include <string_view>

#include "shared/logging.h"
#include "shared/ports/clock.h"

namespace imagenote {

// Destination for formatted log records. Write is called once per record with
// a single line that has no trailing newline and contains no raw control
// characters; implementations append the record terminator.
class ILogSink {
 public:
  virtual ~ILogSink() = default;

  virtual void Write(std::string_view line) = 0;
};

// Writes each record to stderr followed by a newline, flushing immediately.
class StderrSink final : public ILogSink {
 public:
  void Write(std::string_view line) override;
};

// Thread-safe structured logger. Records use UTC timestamps with millisecond
// precision, escape control characters in values, and redact sensitive field
// keys. Request and response bodies must never be passed as fields.
class StructuredLogger final : public ILogger {
 public:
  StructuredLogger(LogLevel min_level, ILogSink& sink, IClock& clock);

  bool Enabled(LogLevel level) const override;

  void Log(LogLevel level, std::string_view event,
           std::initializer_list<LogField> fields = {}) override;

 private:
  LogLevel min_level_;
  ILogSink& sink_;
  IClock& clock_;
  std::mutex mutex_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_LOGGING_LOGGER_H_

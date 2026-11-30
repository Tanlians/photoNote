#ifndef IMAGENOTE_SHARED_LOGGING_H_
#define IMAGENOTE_SHARED_LOGGING_H_

#include <initializer_list>
#include <string>
#include <string_view>

namespace imagenote {

enum class LogLevel { kDebug, kInfo, kWarn, kError };

struct LogField {
  std::string key;
  std::string value;
};

// Structured logging port. Implementations own formatting, sinks, redaction,
// and synchronization.
class ILogger {
 public:
  virtual ~ILogger() = default;

  virtual bool Enabled(LogLevel level) const = 0;

  virtual void Log(LogLevel level, std::string_view event,
                   std::initializer_list<LogField> fields = {}) = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_LOGGING_H_

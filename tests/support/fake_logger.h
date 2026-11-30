#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_LOGGER_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_LOGGER_H_

#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shared/logging.h"

namespace imagenote {

// Test-local ILogger that records every call. Deliberately independent of
// imagenote_platform so delivery tests do not gain an infrastructure dependency.
class FakeLogger final : public ILogger {
 public:
  struct Entry {
    LogLevel level;
    std::string event;
    std::vector<LogField> fields;
  };

  bool Enabled(LogLevel) const override {
    return true;
  }

  void Log(LogLevel level, std::string_view event,
           std::initializer_list<LogField> fields) override {
    Entry entry;
    entry.level = level;
    entry.event = std::string(event);
    entry.fields.assign(fields.begin(), fields.end());
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.push_back(std::move(entry));
  }

  std::vector<Entry> Entries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
  }

  void Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
  }

 private:
  mutable std::mutex mutex_;
  std::vector<Entry> entries_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_LOGGER_H_

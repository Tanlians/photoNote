#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_LOG_SINK_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_LOG_SINK_H_

#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "platform/logging/logger.h"

namespace imagenote {

// Capturing ILogSink. Write receives one complete record without a trailing
// newline, matching the ILogSink contract; each call is stored as one line.
class FakeLogSink final : public ILogSink {
 public:
  void Write(std::string_view line) override {
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.emplace_back(line);
  }

  std::vector<std::string> Lines() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lines_;
  }

  std::size_t Size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lines_.size();
  }

 private:
  mutable std::mutex mutex_;
  std::vector<std::string> lines_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_LOG_SINK_H_

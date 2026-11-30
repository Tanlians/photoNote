#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_CLOCK_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_CLOCK_H_

#include <chrono>

#include "shared/ports/clock.h"

namespace imagenote {

// Deterministic IClock for tests. Defaults to the Unix epoch.
class FakeClock final : public IClock {
 public:
  using TimePoint = std::chrono::system_clock::time_point;

  FakeClock() = default;
  explicit FakeClock(TimePoint now) : now_(now) {
  }

  TimePoint Now() const override {
    return now_;
  }

  void SetNow(TimePoint now) {
    now_ = now;
  }

  void Advance(std::chrono::milliseconds delta) {
    now_ += delta;
  }

 private:
  TimePoint now_{};
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_CLOCK_H_

#ifndef IMAGENOTE_PLATFORM_TIME_SYSTEM_CLOCK_H_
#define IMAGENOTE_PLATFORM_TIME_SYSTEM_CLOCK_H_

#include <chrono>

#include "shared/ports/clock.h"

namespace imagenote {

// IClock backed by std::chrono::system_clock, which reports UTC time points.
class SystemClock final : public IClock {
 public:
  std::chrono::system_clock::time_point Now() const override;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_TIME_SYSTEM_CLOCK_H_

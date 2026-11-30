#include "platform/time/system_clock.h"

namespace imagenote {

std::chrono::system_clock::time_point SystemClock::Now() const {
  return std::chrono::system_clock::now();
}

}  // namespace imagenote

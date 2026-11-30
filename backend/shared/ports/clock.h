#ifndef IMAGENOTE_SHARED_PORTS_CLOCK_H_
#define IMAGENOTE_SHARED_PORTS_CLOCK_H_

#include <chrono>

namespace imagenote {

// Injectable time source. Implementations return UTC system time so callers
// can use deterministic fakes in tests.
class IClock {
 public:
  virtual ~IClock() = default;

  virtual std::chrono::system_clock::time_point Now() const = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_PORTS_CLOCK_H_

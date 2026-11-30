#ifndef IMAGENOTE_SHARED_PORTS_RANDOM_H_
#define IMAGENOTE_SHARED_PORTS_RANDOM_H_

#include <cstddef>
#include <string>

#include "shared/result.h"

namespace imagenote {

// Injectable source of cryptographically secure random bytes. Implementations
// return exactly `count` bytes; a count of zero returns an empty string.
class IRandom {
 public:
  virtual ~IRandom() = default;

  virtual Result<std::string> Bytes(std::size_t count) = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_PORTS_RANDOM_H_

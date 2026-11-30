#ifndef IMAGENOTE_SHARED_PORTS_CACHE_H_
#define IMAGENOTE_SHARED_PORTS_CACHE_H_

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {

// Rebuildable cache port. Redis is the Phase 1 adapter; callers must treat
// cache failures as non-fatal unless the operation explicitly requires it.
class ICache {
 public:
  virtual ~ICache() = default;

  virtual Result<std::optional<std::string>> Get(std::string_view key) = 0;
  virtual Status Set(std::string_view key, std::string_view value, std::chrono::seconds ttl) = 0;
  virtual Status Delete(std::string_view key) = 0;
  virtual Status Ping() = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_PORTS_CACHE_H_

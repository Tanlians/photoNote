#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_CACHE_LOGIN_RATE_LIMITER_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_CACHE_LOGIN_RATE_LIMITER_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

#include "modules/identity/ports/login_rate_limiter.h"
#include "shared/ports/cache.h"

namespace imagenote {
namespace identity {

// Redis-backed fixed-window limiter keyed by normalized username + client IP.
// The counter is reset after a successful login so normal users are not
// penalized for occasional typos.
class CacheLoginRateLimiter final : public ILoginRateLimiter {
 public:
  CacheLoginRateLimiter(ICache& cache, std::uint32_t max_attempts, std::chrono::seconds window);

  Result<bool> AllowAttempt(const LoginAttempt& attempt) override;
  Status Reset(const LoginAttempt& attempt) override;

 private:
  Result<std::string> KeyFor(const LoginAttempt& attempt) const;

  ICache& cache_;
  std::uint32_t max_attempts_;
  std::chrono::seconds window_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_CACHE_LOGIN_RATE_LIMITER_H_

#ifndef IMAGENOTE_MODULES_IDENTITY_PORTS_LOGIN_RATE_LIMITER_H_
#define IMAGENOTE_MODULES_IDENTITY_PORTS_LOGIN_RATE_LIMITER_H_

#include <string>

#include "shared/result.h"

namespace imagenote {
namespace identity {

struct LoginAttempt {
  // Normalized username, or a stable placeholder when the input is invalid.
  std::string username;
  std::string client_ip;
};

class ILoginRateLimiter {
 public:
  virtual ~ILoginRateLimiter() = default;

  // Consumes one attempt and returns true when it is within the limit.
  // Storage failures are returned as errors so the caller can fail closed.
  virtual Result<bool> AllowAttempt(const LoginAttempt& attempt) = 0;

  // Clears the counter after successful authentication. Idempotent.
  virtual Status Reset(const LoginAttempt& attempt) = 0;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_PORTS_LOGIN_RATE_LIMITER_H_

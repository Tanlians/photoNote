#include "modules/identity/infrastructure/cache_login_rate_limiter.h"

#include <chrono>
#include <string>
#include <string_view>

#include "platform/crypto/sha256.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error LimiterError(std::string detail) {
  return Error{ErrorCode::kInternal, "login rate limiter failed", std::move(detail), ""};
}

}  // namespace

CacheLoginRateLimiter::CacheLoginRateLimiter(ICache& cache, std::uint32_t max_attempts,
                                             std::chrono::seconds window)
    : cache_(cache), max_attempts_(max_attempts), window_(window) {
}

Result<std::string> CacheLoginRateLimiter::KeyFor(const LoginAttempt& attempt) const {
  if (max_attempts_ == 0 || window_.count() <= 0) {
    return Result<std::string>::Err(LimiterError("invalid limiter configuration"));
  }
  std::string material;
  material.reserve(attempt.username.size() + attempt.client_ip.size() + 1);
  material.append(attempt.username);
  material.push_back('\n');
  material.append(attempt.client_ip);
  const std::string digest = Sha256Hex(material);
  if (digest.empty()) {
    return Result<std::string>::Err(LimiterError("SHA-256 failed"));
  }
  return Result<std::string>::Ok("identity:login:" + digest);
}

Result<bool> CacheLoginRateLimiter::AllowAttempt(const LoginAttempt& attempt) {
  auto key = KeyFor(attempt);
  if (!key.ok()) {
    return Result<bool>::Err(key.error());
  }
  auto count = cache_.Increment(key.value(), window_);
  if (!count.ok()) {
    return Result<bool>::Err(count.error());
  }
  return Result<bool>::Ok(count.value() <= max_attempts_);
}

Status CacheLoginRateLimiter::Reset(const LoginAttempt& attempt) {
  auto key = KeyFor(attempt);
  if (!key.ok()) {
    return Status::Err(key.error());
  }
  return cache_.Delete(key.value());
}

}  // namespace identity
}  // namespace imagenote

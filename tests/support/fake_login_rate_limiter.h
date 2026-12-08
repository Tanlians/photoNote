#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_LOGIN_RATE_LIMITER_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_LOGIN_RATE_LIMITER_H_

#include <cstddef>
#include <string>

#include "modules/identity/ports/login_rate_limiter.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class FakeLoginRateLimiter final : public ILoginRateLimiter {
 public:
  Result<bool> AllowAttempt(const LoginAttempt& attempt) override {
    if (fail_) {
      return Result<bool>::Err(Error{ErrorCode::kUnavailable, "fake limiter unavailable", "", ""});
    }
    ++attempts_;
    last_attempt_ = attempt;
    return Result<bool>::Ok(allow_);
  }

  Status Reset(const LoginAttempt& attempt) override {
    ++resets_;
    last_reset_ = attempt;
    if (reset_fail_) {
      return Status::Err(Error{ErrorCode::kUnavailable, "fake limiter unavailable", "", ""});
    }
    return Status::Ok();
  }

  void SetAllow(bool allow) {
    allow_ = allow;
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

  void SetResetFail(bool fail) {
    reset_fail_ = fail;
  }

  std::size_t attempts() const {
    return attempts_;
  }

  std::size_t resets() const {
    return resets_;
  }

  const LoginAttempt& last_attempt() const {
    return last_attempt_;
  }

  const LoginAttempt& last_reset() const {
    return last_reset_;
  }

 private:
  bool allow_ = true;
  bool fail_ = false;
  bool reset_fail_ = false;
  std::size_t attempts_ = 0;
  std::size_t resets_ = 0;
  LoginAttempt last_attempt_;
  LoginAttempt last_reset_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_LOGIN_RATE_LIMITER_H_

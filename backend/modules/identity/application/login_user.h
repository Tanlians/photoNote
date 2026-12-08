#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_LOGIN_USER_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_LOGIN_USER_H_

#include <chrono>
#include <string>
#include <string_view>

#include "modules/identity/domain/user.h"
#include "modules/identity/ports/login_rate_limiter.h"
#include "modules/identity/ports/password_hasher.h"
#include "modules/identity/ports/session_repository.h"
#include "modules/identity/ports/token_generator.h"
#include "modules/identity/ports/user_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

struct LoginUserResult {
  std::string token;
  std::chrono::system_clock::time_point expires_at;
  UserProfile user;
};

class LoginUser {
 public:
  LoginUser(IUserRepository& users, ISessionRepository& sessions, IPasswordHasher& hasher,
            ITokenGenerator& tokens, IClock& clock, std::chrono::seconds session_ttl,
            ILoginRateLimiter& rate_limiter);

  Result<LoginUserResult> Execute(std::string_view username, std::string_view password,
                                  std::string_view client_ip) const;

 private:
  IUserRepository& users_;
  ISessionRepository& sessions_;
  IPasswordHasher& hasher_;
  ITokenGenerator& tokens_;
  IClock& clock_;
  std::chrono::seconds session_ttl_;
  ILoginRateLimiter& rate_limiter_;
  // Used to keep unknown-user logins close to the cost of a real verification.
  std::string dummy_hash_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_LOGIN_USER_H_

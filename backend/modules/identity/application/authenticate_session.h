#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_AUTHENTICATE_SESSION_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_AUTHENTICATE_SESSION_H_

#include <chrono>
#include <cstdint>
#include <string_view>

#include "modules/identity/ports/session_repository.h"
#include "modules/identity/ports/token_generator.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

struct AuthenticatedSession {
  std::uint64_t user_id = 0;
  std::uint64_t session_id = 0;
  std::chrono::system_clock::time_point expires_at{};
};

class AuthenticateSession {
 public:
  AuthenticateSession(ISessionRepository& sessions, ITokenGenerator& tokens, IClock& clock);

  Result<AuthenticatedSession> Execute(std::string_view token) const;

 private:
  ISessionRepository& sessions_;
  ITokenGenerator& tokens_;
  IClock& clock_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_AUTHENTICATE_SESSION_H_

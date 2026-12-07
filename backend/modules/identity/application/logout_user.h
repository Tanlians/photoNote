#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_LOGOUT_USER_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_LOGOUT_USER_H_

#include <cstdint>

#include "modules/identity/ports/session_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class LogoutUser {
 public:
  LogoutUser(ISessionRepository& sessions, IClock& clock);

  Status Execute(std::uint64_t session_id) const;

 private:
  ISessionRepository& sessions_;
  IClock& clock_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_LOGOUT_USER_H_

#include "modules/identity/application/logout_user.h"

#include <cstdint>

#include "modules/identity/application/errors.h"

namespace imagenote {
namespace identity {

LogoutUser::LogoutUser(ISessionRepository& sessions, IClock& clock)
    : sessions_(sessions), clock_(clock) {
}

Status LogoutUser::Execute(std::uint64_t session_id) const {
  if (session_id == 0) {
    return Status::Err(internal::Unauthenticated());
  }
  return sessions_.Revoke(session_id, clock_.Now());
}

}  // namespace identity
}  // namespace imagenote

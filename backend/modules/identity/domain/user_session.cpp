#include "modules/identity/domain/user_session.h"

#include <chrono>

namespace imagenote {
namespace identity {

bool UserSession::IsActiveAt(std::chrono::system_clock::time_point now) const {
  return !revoked_at.has_value() && now < expires_at;
}

}  // namespace identity
}  // namespace imagenote

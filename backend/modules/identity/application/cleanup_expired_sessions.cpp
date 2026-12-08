#include "modules/identity/application/cleanup_expired_sessions.h"

namespace imagenote {
namespace identity {

CleanupExpiredSessions::CleanupExpiredSessions(ISessionRepository& sessions, IClock& clock)
    : sessions_(sessions), clock_(clock) {
}

Result<std::uint64_t> CleanupExpiredSessions::Execute() const {
  return sessions_.DeleteExpired(clock_.Now());
}

}  // namespace identity
}  // namespace imagenote

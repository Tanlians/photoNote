#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_CLEANUP_EXPIRED_SESSIONS_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_CLEANUP_EXPIRED_SESSIONS_H_

#include <cstdint>

#include "modules/identity/ports/session_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class CleanupExpiredSessions {
 public:
  CleanupExpiredSessions(ISessionRepository& sessions, IClock& clock);

  // Deletes all sessions whose expires_at is at or before "now".
  Result<std::uint64_t> Execute() const;

 private:
  ISessionRepository& sessions_;
  IClock& clock_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_CLEANUP_EXPIRED_SESSIONS_H_

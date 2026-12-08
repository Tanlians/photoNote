#ifndef IMAGENOTE_MODULES_IDENTITY_PORTS_SESSION_REPOSITORY_H_
#define IMAGENOTE_MODULES_IDENTITY_PORTS_SESSION_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "modules/identity/domain/user_session.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class ISessionRepository {
 public:
  virtual ~ISessionRepository() = default;

  virtual Result<std::uint64_t> Create(const UserSession& session) = 0;
  virtual Result<std::optional<UserSession>> FindByTokenHash(std::string_view token_hash) = 0;

  // Revocation is idempotent: revoking an already-revoked/missing session is
  // not an error, but storage failures are.
  virtual Status Revoke(std::uint64_t session_id,
                        std::chrono::system_clock::time_point revoked_at) = 0;

  // Deletes expired sessions and returns the number of removed rows.
  virtual Result<std::uint64_t> DeleteExpired(std::chrono::system_clock::time_point now) = 0;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_PORTS_SESSION_REPOSITORY_H_

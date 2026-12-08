#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_SESSION_REPOSITORY_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_SESSION_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "modules/identity/domain/user_session.h"
#include "modules/identity/ports/session_repository.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class MySqlSessionRepository final : public ISessionRepository {
 public:
  explicit MySqlSessionRepository(IMySqlClient& client);

  Result<std::uint64_t> Create(const UserSession& session) override;
  Result<std::optional<UserSession>> FindByTokenHash(std::string_view token_hash) override;
  Status Revoke(std::uint64_t session_id,
                std::chrono::system_clock::time_point revoked_at) override;
  Result<std::uint64_t> DeleteExpired(std::chrono::system_clock::time_point now) override;

 private:
  IMySqlClient& client_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_SESSION_REPOSITORY_H_

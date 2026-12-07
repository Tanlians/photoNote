#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_USER_REPOSITORY_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_USER_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "modules/identity/domain/profile.h"
#include "modules/identity/domain/user.h"
#include "modules/identity/ports/user_repository.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class MySqlUserRepository final : public IUserRepository {
 public:
  explicit MySqlUserRepository(IMySqlClient& client);

  Result<std::uint64_t> Create(const User& user) override;
  Result<std::optional<User>> FindByUsername(std::string_view username) override;
  Result<std::optional<User>> FindById(std::uint64_t user_id) override;
  Status UpdateProfile(std::uint64_t user_id, const Profile& profile,
                       std::chrono::system_clock::time_point updated_at) override;

 private:
  IMySqlClient& client_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_USER_REPOSITORY_H_

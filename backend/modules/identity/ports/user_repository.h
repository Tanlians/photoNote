#ifndef IMAGENOTE_MODULES_IDENTITY_PORTS_USER_REPOSITORY_H_
#define IMAGENOTE_MODULES_IDENTITY_PORTS_USER_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "modules/identity/domain/profile.h"
#include "modules/identity/domain/user.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class IUserRepository {
 public:
  virtual ~IUserRepository() = default;

  // Persists a new user and returns the generated id. Implementations must map
  // a duplicate username to ErrorCode::kConflict.
  virtual Result<std::uint64_t> Create(const User& user) = 0;

  virtual Result<std::optional<User>> FindByUsername(std::string_view username) = 0;
  virtual Result<std::optional<User>> FindById(std::uint64_t user_id) = 0;

  virtual Status UpdateProfile(std::uint64_t user_id, const Profile& profile,
                               std::chrono::system_clock::time_point updated_at) = 0;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_PORTS_USER_REPOSITORY_H_

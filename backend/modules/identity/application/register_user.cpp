#include "modules/identity/application/register_user.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <utility>

#include "modules/identity/application/errors.h"

namespace imagenote {
namespace identity {

RegisterUser::RegisterUser(IUserRepository& users, IPasswordHasher& hasher, IClock& clock)
    : users_(users), hasher_(hasher), clock_(clock) {
}

Result<UserProfile> RegisterUser::Execute(const RegisterUserRequest& request) const {
  auto username = NormalizeUsername(request.username);
  if (!username.ok()) {
    return Result<UserProfile>::Err(username.error());
  }
  const Status password_status = ValidatePassword(request.password);
  if (!password_status.ok()) {
    return Result<UserProfile>::Err(password_status.error());
  }
  auto profile = MakeProfile(request.display_name, "");
  if (!profile.ok()) {
    return Result<UserProfile>::Err(profile.error());
  }

  auto hash = hasher_.Hash(request.password);
  if (!hash.ok()) {
    return Result<UserProfile>::Err(hash.error());
  }

  const auto now = clock_.Now();
  User user;
  user.username = std::move(username).value();
  user.password_hash = std::move(hash).value();
  user.profile = std::move(profile).value();
  user.status = UserStatus::kActive;
  user.created_at = now;
  user.updated_at = now;

  auto id = users_.Create(user);
  if (!id.ok()) {
    return Result<UserProfile>::Err(id.error());
  }
  user.id = id.value();
  return Result<UserProfile>::Ok(ToPublicProfile(user));
}

}  // namespace identity
}  // namespace imagenote

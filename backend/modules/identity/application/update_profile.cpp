#include "modules/identity/application/update_profile.h"

#include <cstdint>
#include <string>
#include <utility>

#include "modules/identity/application/errors.h"

namespace imagenote {
namespace identity {

UpdateProfile::UpdateProfile(IUserRepository& users, IClock& clock) : users_(users), clock_(clock) {
}

Result<UserProfile> UpdateProfile::Execute(std::uint64_t user_id,
                                           const UpdateProfileRequest& request) const {
  if (user_id == 0) {
    return Result<UserProfile>::Err(internal::Unauthenticated());
  }
  if (!request.display_name.has_value() && !request.bio.has_value()) {
    return Result<UserProfile>::Err(internal::Invalid("display_name or bio is required"));
  }

  auto found = users_.FindById(user_id);
  if (!found.ok()) {
    return Result<UserProfile>::Err(found.error());
  }
  if (!found.value().has_value() || !IsActive(*found.value())) {
    return Result<UserProfile>::Err(internal::NotFound());
  }
  User user = std::move(found).value().value();

  const std::string display_name =
      request.display_name.has_value() ? *request.display_name : user.profile.display_name;
  const std::string bio = request.bio.has_value() ? *request.bio : user.profile.bio;
  auto profile = MakeProfile(display_name, bio);
  if (!profile.ok()) {
    return Result<UserProfile>::Err(profile.error());
  }

  const auto now = clock_.Now();
  const Status updated = users_.UpdateProfile(user_id, profile.value(), now);
  if (!updated.ok()) {
    return Result<UserProfile>::Err(updated.error());
  }

  user.profile = std::move(profile).value();
  user.updated_at = now;
  return Result<UserProfile>::Ok(ToPublicProfile(user));
}

}  // namespace identity
}  // namespace imagenote

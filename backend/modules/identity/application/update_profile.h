#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_UPDATE_PROFILE_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_UPDATE_PROFILE_H_

#include <cstdint>
#include <optional>
#include <string>

#include "modules/identity/domain/user.h"
#include "modules/identity/ports/user_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

struct UpdateProfileRequest {
  std::optional<std::string> display_name;
  std::optional<std::string> bio;
};

class UpdateProfile {
 public:
  UpdateProfile(IUserRepository& users, IClock& clock);

  Result<UserProfile> Execute(std::uint64_t user_id, const UpdateProfileRequest& request) const;

 private:
  IUserRepository& users_;
  IClock& clock_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_UPDATE_PROFILE_H_

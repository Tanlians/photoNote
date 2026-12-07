#include "modules/identity/application/get_current_user.h"

#include <cstdint>
#include <utility>

#include "modules/identity/application/errors.h"

namespace imagenote {
namespace identity {

GetCurrentUser::GetCurrentUser(IUserRepository& users) : users_(users) {
}

Result<UserProfile> GetCurrentUser::Execute(std::uint64_t user_id) const {
  if (user_id == 0) {
    return Result<UserProfile>::Err(internal::Unauthenticated());
  }
  auto user = users_.FindById(user_id);
  if (!user.ok()) {
    return Result<UserProfile>::Err(user.error());
  }
  if (!user.value().has_value() || !IsActive(*user.value())) {
    return Result<UserProfile>::Err(internal::Unauthenticated());
  }
  return Result<UserProfile>::Ok(ToPublicProfile(*user.value()));
}

}  // namespace identity
}  // namespace imagenote

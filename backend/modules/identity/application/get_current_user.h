#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_GET_CURRENT_USER_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_GET_CURRENT_USER_H_

#include <cstdint>

#include "modules/identity/domain/user.h"
#include "modules/identity/ports/user_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class GetCurrentUser {
 public:
  explicit GetCurrentUser(IUserRepository& users);

  Result<UserProfile> Execute(std::uint64_t user_id) const;

 private:
  IUserRepository& users_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_GET_CURRENT_USER_H_

#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_REGISTER_USER_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_REGISTER_USER_H_

#include <string>

#include "modules/identity/domain/user.h"
#include "modules/identity/ports/password_hasher.h"
#include "modules/identity/ports/user_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

struct RegisterUserRequest {
  std::string username;
  std::string password;
  std::string display_name;
};

class RegisterUser {
 public:
  RegisterUser(IUserRepository& users, IPasswordHasher& hasher, IClock& clock);

  Result<UserProfile> Execute(const RegisterUserRequest& request) const;

 private:
  IUserRepository& users_;
  IPasswordHasher& hasher_;
  IClock& clock_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_REGISTER_USER_H_

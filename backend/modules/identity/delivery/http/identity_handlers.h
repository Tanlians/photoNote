#ifndef IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_IDENTITY_HANDLERS_H_
#define IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_IDENTITY_HANDLERS_H_

#include "delivery/http/http_request.h"
#include "modules/identity/application/authenticate_session.h"
#include "modules/identity/application/get_current_user.h"
#include "modules/identity/application/get_user.h"
#include "modules/identity/application/login_user.h"
#include "modules/identity/application/logout_user.h"
#include "modules/identity/application/register_user.h"
#include "modules/identity/application/update_profile.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class IdentityHandlers {
 public:
  IdentityHandlers(RegisterUser& register_user, LoginUser& login_user, LogoutUser& logout_user,
                   GetCurrentUser& get_current_user, GetUser& get_user,
                   UpdateProfile& update_profile);

  Status Register(const HttpRequestContext& request, HttpResponse& response) const;
  Status Login(const HttpRequestContext& request, HttpResponse& response) const;
  Status Logout(const HttpRequestContext& request, HttpResponse& response) const;
  Status Me(const HttpRequestContext& request, HttpResponse& response) const;
  Status GetUserById(const HttpRequestContext& request, HttpResponse& response) const;
  Status UpdateUserProfile(const HttpRequestContext& request, HttpResponse& response) const;

 private:
  RegisterUser& register_user_;
  LoginUser& login_user_;
  LogoutUser& logout_user_;
  GetCurrentUser& get_current_user_;
  GetUser& get_user_;
  UpdateProfile& update_profile_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_IDENTITY_HANDLERS_H_

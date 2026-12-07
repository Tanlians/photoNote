#ifndef IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_IDENTITY_DTO_H_
#define IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_IDENTITY_DTO_H_

#include <string>

#include "delivery/http/http_request.h"
#include "delivery/http/json_object.h"
#include "modules/identity/application/login_user.h"
#include "modules/identity/application/register_user.h"
#include "modules/identity/application/update_profile.h"
#include "modules/identity/domain/user.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

struct RegisterRequestDto {
  std::string username;
  std::string password;
  std::string display_name;
};

struct LoginRequestDto {
  std::string username;
  std::string password;
};

Result<RegisterRequestDto> ParseRegisterRequest(const HttpRequestContext& request);
Result<LoginRequestDto> ParseLoginRequest(const HttpRequestContext& request);
Result<UpdateProfileRequest> ParseUpdateProfileRequest(const HttpRequestContext& request);

JsonObject UserJson(const UserProfile& user);
std::string FormatApiTime(std::chrono::system_clock::time_point time);

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_IDENTITY_DTO_H_

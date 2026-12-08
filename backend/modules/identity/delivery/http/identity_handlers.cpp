#include "modules/identity/delivery/http/identity_handlers.h"

#include <charconv>
#include <cstdint>
#include <string>
#include <system_error>
#include <utility>

#include "delivery/http/json_response.h"
#include "modules/identity/delivery/http/identity_dto.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error Unauthenticated() {
  return Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""};
}

Error Invalid(const char* detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", detail, ""};
}

Status Success(const JsonObject& data, const HttpRequestContext& request, HttpResponse& response,
               int status = 200) {
  response.status = status;
  response.body = JsonResponse::Success(data, request.request_id);
  return Status::Ok();
}

Result<std::uint64_t> ParseUserId(const HttpRequestContext& request, const char* name) {
  const auto it = request.path_params.find(name);
  if (it == request.path_params.end() || it->second.empty()) {
    return Result<std::uint64_t>::Err(Invalid("missing user id"));
  }
  std::uint64_t value = 0;
  const char* begin = it->second.data();
  const char* end = begin + it->second.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end || value == 0) {
    return Result<std::uint64_t>::Err(Invalid("invalid user id"));
  }
  return Result<std::uint64_t>::Ok(value);
}

}  // namespace

IdentityHandlers::IdentityHandlers(RegisterUser& register_user, LoginUser& login_user,
                                   LogoutUser& logout_user, GetCurrentUser& get_current_user,
                                   GetUser& get_user, UpdateProfile& update_profile)
    : register_user_(register_user),
      login_user_(login_user),
      logout_user_(logout_user),
      get_current_user_(get_current_user),
      get_user_(get_user),
      update_profile_(update_profile) {
}

Status IdentityHandlers::Register(const HttpRequestContext& request, HttpResponse& response) const {
  auto dto = ParseRegisterRequest(request);
  if (!dto.ok()) {
    return Status::Err(dto.error());
  }
  RegisterRequestDto parsed = std::move(dto).value();
  RegisterUserRequest use_case_request;
  use_case_request.username = std::move(parsed.username);
  use_case_request.password = std::move(parsed.password);
  use_case_request.display_name = std::move(parsed.display_name);

  auto user = register_user_.Execute(use_case_request);
  if (!user.ok()) {
    return Status::Err(user.error());
  }
  JsonObject data;
  data.AddObject("user", UserJson(user.value()));
  return Success(data, request, response, 201);
}

Status IdentityHandlers::Login(const HttpRequestContext& request, HttpResponse& response) const {
  auto dto = ParseLoginRequest(request);
  if (!dto.ok()) {
    return Status::Err(dto.error());
  }
  auto result = login_user_.Execute(dto.value().username, dto.value().password, request.client_ip);
  if (!result.ok()) {
    return Status::Err(result.error());
  }
  JsonObject data;
  data.AddString("token", result.value().token);
  data.AddString("expires_at", FormatApiTime(result.value().expires_at));
  data.AddObject("user", UserJson(result.value().user));
  return Success(data, request, response);
}

Status IdentityHandlers::Logout(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.session_id.has_value()) {
    return Status::Err(Unauthenticated());
  }
  const Status status = logout_user_.Execute(request.session_id.value());
  if (!status.ok()) {
    return status;
  }
  JsonObject data;
  return Success(data, request, response);
}

Status IdentityHandlers::Me(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) {
    return Status::Err(Unauthenticated());
  }
  auto user = get_current_user_.Execute(request.user_id.value());
  if (!user.ok()) {
    return Status::Err(user.error());
  }
  JsonObject data;
  data.AddObject("user", UserJson(user.value()));
  return Success(data, request, response);
}

Status IdentityHandlers::GetUserById(const HttpRequestContext& request,
                                     HttpResponse& response) const {
  auto user_id = ParseUserId(request, "user_id");
  if (!user_id.ok()) {
    return Status::Err(user_id.error());
  }
  auto user = get_user_.Execute(user_id.value());
  if (!user.ok()) {
    return Status::Err(user.error());
  }
  JsonObject data;
  data.AddObject("user", UserJson(user.value()));
  return Success(data, request, response);
}

Status IdentityHandlers::UpdateUserProfile(const HttpRequestContext& request,
                                           HttpResponse& response) const {
  if (!request.user_id.has_value()) {
    return Status::Err(Unauthenticated());
  }
  auto dto = ParseUpdateProfileRequest(request);
  if (!dto.ok()) {
    return Status::Err(dto.error());
  }
  auto user = update_profile_.Execute(request.user_id.value(), dto.value());
  if (!user.ok()) {
    return Status::Err(user.error());
  }
  JsonObject data;
  data.AddObject("user", UserJson(user.value()));
  return Success(data, request, response);
}

}  // namespace identity
}  // namespace imagenote

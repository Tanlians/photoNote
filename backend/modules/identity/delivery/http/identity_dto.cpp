#include "modules/identity/delivery/http/identity_dto.h"

#include <chrono>
#include <ctime>
#include <string>
#include <utility>

#include "delivery/http/json_reader.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", std::move(detail), ""};
}

Result<JsonReader> ParseBody(const HttpRequestContext& request) {
  if (request.body.empty()) {
    return Result<JsonReader>::Err(Invalid("request body is required"));
  }
  return JsonReader::Parse(request.body);
}

}  // namespace

Result<RegisterRequestDto> ParseRegisterRequest(const HttpRequestContext& request) {
  auto reader = ParseBody(request);
  if (!reader.ok()) {
    return Result<RegisterRequestDto>::Err(reader.error());
  }
  auto username = reader.value().GetString("username");
  if (!username.ok()) return Result<RegisterRequestDto>::Err(username.error());
  auto password = reader.value().GetString("password");
  if (!password.ok()) return Result<RegisterRequestDto>::Err(password.error());
  auto display_name = reader.value().GetString("display_name");
  if (!display_name.ok()) return Result<RegisterRequestDto>::Err(display_name.error());

  RegisterRequestDto dto;
  dto.username = std::move(username).value();
  dto.password = std::move(password).value();
  dto.display_name = std::move(display_name).value();
  return Result<RegisterRequestDto>::Ok(std::move(dto));
}

Result<LoginRequestDto> ParseLoginRequest(const HttpRequestContext& request) {
  auto reader = ParseBody(request);
  if (!reader.ok()) {
    return Result<LoginRequestDto>::Err(reader.error());
  }
  auto username = reader.value().GetString("username");
  if (!username.ok()) return Result<LoginRequestDto>::Err(username.error());
  auto password = reader.value().GetString("password");
  if (!password.ok()) return Result<LoginRequestDto>::Err(password.error());

  LoginRequestDto dto;
  dto.username = std::move(username).value();
  dto.password = std::move(password).value();
  return Result<LoginRequestDto>::Ok(std::move(dto));
}

Result<UpdateProfileRequest> ParseUpdateProfileRequest(const HttpRequestContext& request) {
  auto reader = ParseBody(request);
  if (!reader.ok()) {
    return Result<UpdateProfileRequest>::Err(reader.error());
  }

  UpdateProfileRequest dto;
  if (reader.value().Has("display_name")) {
    auto display_name = reader.value().GetString("display_name");
    if (!display_name.ok()) return Result<UpdateProfileRequest>::Err(display_name.error());
    dto.display_name = std::move(display_name).value();
  }
  if (reader.value().Has("bio")) {
    auto bio = reader.value().GetString("bio");
    if (!bio.ok()) return Result<UpdateProfileRequest>::Err(bio.error());
    dto.bio = std::move(bio).value();
  }
  if (!dto.display_name.has_value() && !dto.bio.has_value()) {
    return Result<UpdateProfileRequest>::Err(Invalid("display_name or bio is required"));
  }
  return Result<UpdateProfileRequest>::Ok(std::move(dto));
}

std::string FormatApiTime(std::chrono::system_clock::time_point time) {
  const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
  std::tm utc{};
  gmtime_r(&seconds, &utc);
  char buffer[32];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
  return std::string(buffer);
}

JsonObject UserJson(const UserProfile& user) {
  JsonObject object;
  object.AddInt64("id", static_cast<std::int64_t>(user.id));
  object.AddString("username", user.username);
  object.AddString("display_name", user.display_name);
  object.AddString("bio", user.bio);
  object.AddString("created_at", FormatApiTime(user.created_at));
  return object;
}

}  // namespace identity
}  // namespace imagenote

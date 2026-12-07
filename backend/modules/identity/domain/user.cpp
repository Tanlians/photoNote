#include "modules/identity/domain/user.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

constexpr std::size_t kMinUsernameBytes = 3;
constexpr std::size_t kMaxUsernameBytes = 32;
constexpr std::size_t kMinPasswordBytes = 8;
constexpr std::size_t kMaxPasswordBytes = 128;

Error Invalid(const char* message, std::string detail) {
  return Error{ErrorCode::kInvalidArgument, message, std::move(detail), ""};
}

bool IsUsernameByte(char c) {
  const auto byte = static_cast<unsigned char>(c);
  return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_';
}

std::string TrimAscii(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return std::string(text.substr(begin, end - begin));
}

}  // namespace

Result<std::string> NormalizeUsername(std::string_view username) {
  std::string normalized = TrimAscii(username);
  for (char& c : normalized) {
    const auto byte = static_cast<unsigned char>(c);
    if (byte >= 'A' && byte <= 'Z') {
      c = static_cast<char>(byte - 'A' + 'a');
    }
  }
  if (normalized.size() < kMinUsernameBytes || normalized.size() > kMaxUsernameBytes) {
    return Result<std::string>::Err(
        Invalid("invalid username", "username must be 3-32 characters"));
  }
  for (const char c : normalized) {
    if (!IsUsernameByte(c)) {
      return Result<std::string>::Err(
          Invalid("invalid username", "username may contain only a-z, 0-9 and _"));
    }
  }
  return Result<std::string>::Ok(std::move(normalized));
}

Status ValidatePassword(std::string_view password) {
  if (password.size() < kMinPasswordBytes || password.size() > kMaxPasswordBytes) {
    return Status::Err(Invalid("invalid password", "password must be 8-128 bytes"));
  }
  if (password.find('\0') != std::string_view::npos) {
    return Status::Err(Invalid("invalid password", "password must not contain NUL"));
  }
  return Status::Ok();
}

bool IsActive(const User& user) {
  return user.status == UserStatus::kActive;
}

UserProfile ToPublicProfile(const User& user) {
  UserProfile profile;
  profile.id = user.id;
  profile.username = user.username;
  profile.display_name = user.profile.display_name;
  profile.bio = user.profile.bio;
  profile.created_at = user.created_at;
  return profile;
}

}  // namespace identity
}  // namespace imagenote

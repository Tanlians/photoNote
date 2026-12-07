#ifndef IMAGENOTE_MODULES_IDENTITY_DOMAIN_USER_H_
#define IMAGENOTE_MODULES_IDENTITY_DOMAIN_USER_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include "modules/identity/domain/profile.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

enum class UserStatus : std::uint8_t {
  kActive = 1,
  kDisabled = 2,
};

struct User {
  std::uint64_t id = 0;
  std::string username;  // canonical lowercase
  std::string password_hash;
  Profile profile;
  UserStatus status = UserStatus::kActive;
  std::chrono::system_clock::time_point created_at{};
  std::chrono::system_clock::time_point updated_at{};
};

// Public projection. Password hash, status and timestamps other than
// created_at are intentionally omitted.
struct UserProfile {
  std::uint64_t id = 0;
  std::string username;
  std::string display_name;
  std::string bio;
  std::chrono::system_clock::time_point created_at{};
};

// Trims surrounding whitespace, lowercases ASCII letters and validates:
// 3-32 characters from [a-z0-9_].
Result<std::string> NormalizeUsername(std::string_view username);

// Password policy for Phase 2: 8-128 bytes, no NUL. Passwords are not trimmed.
Status ValidatePassword(std::string_view password);

bool IsActive(const User& user);

UserProfile ToPublicProfile(const User& user);

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_DOMAIN_USER_H_

#ifndef IMAGENOTE_MODULES_IDENTITY_DOMAIN_USER_SESSION_H_
#define IMAGENOTE_MODULES_IDENTITY_DOMAIN_USER_SESSION_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace imagenote {
namespace identity {

// Persisted session. Only the token hash is stored; the plaintext token lives
// exclusively in the login response and client.
struct UserSession {
  std::uint64_t id = 0;
  std::uint64_t user_id = 0;
  std::string token_hash;
  std::chrono::system_clock::time_point created_at{};
  std::chrono::system_clock::time_point expires_at{};
  std::optional<std::chrono::system_clock::time_point> revoked_at;

  bool IsActiveAt(std::chrono::system_clock::time_point now) const;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_DOMAIN_USER_SESSION_H_

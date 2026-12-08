#ifndef IMAGENOTE_MODULES_IDENTITY_CONFIG_IDENTITY_CONFIG_H_
#define IMAGENOTE_MODULES_IDENTITY_CONFIG_IDENTITY_CONFIG_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>

#include "shared/result.h"

namespace imagenote {
namespace identity {

struct IdentityConfig {
  std::chrono::seconds session_ttl{std::chrono::hours{24 * 7}};
  std::uint32_t password_hash_iterations = 120000;
  std::size_t hash_workers = 2;
  std::size_t hash_queue_capacity = 64;
  std::size_t token_bytes = 32;
  std::uint32_t login_max_attempts = 5;
  std::chrono::seconds login_window{std::chrono::minutes{15}};
};

// Loads identity.conf. Unknown/duplicate keys and invalid values are rejected.
// The caller decides whether a missing file should fall back to defaults.
Result<IdentityConfig> LoadIdentityConfig(const std::filesystem::path& path);

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_CONFIG_IDENTITY_CONFIG_H_

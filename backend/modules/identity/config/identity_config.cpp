#include "modules/identity/config/identity_config.h"

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include "platform/config/key_value_file.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error ConfigError(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid identity configuration", std::move(detail),
               ""};
}

Error EntryError(const KeyValueEntry& entry, std::string reason) {
  return ConfigError("line " + std::to_string(entry.line_number) + ": " + entry.key + ": " +
                     std::move(reason));
}

Result<std::uint64_t> ParseUnsigned(const KeyValueEntry& entry) {
  std::uint64_t value = 0;
  const char* begin = entry.value.data();
  const char* end = begin + entry.value.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end) {
    return Result<std::uint64_t>::Err(EntryError(entry, "expected a non-negative integer"));
  }
  return Result<std::uint64_t>::Ok(value);
}

Status Apply(const KeyValueEntry& entry, IdentityConfig* config) {
  auto parsed = ParseUnsigned(entry);
  if (!parsed.ok()) {
    return Status::Err(parsed.error());
  }
  const std::uint64_t value = parsed.value();

  if (entry.key == "session.ttl_seconds") {
    if (value < 60 || value > 30ull * 24 * 3600) {
      return Status::Err(EntryError(entry, "must be between 60 and 2592000"));
    }
    config->session_ttl = std::chrono::seconds(value);
    return Status::Ok();
  }
  if (entry.key == "password.iterations") {
    if (value < 1000 || value > 10000000) {
      return Status::Err(EntryError(entry, "must be between 1000 and 10000000"));
    }
    config->password_hash_iterations = static_cast<std::uint32_t>(value);
    return Status::Ok();
  }
  if (entry.key == "password.hash_workers") {
    if (value < 1 || value > 8) {
      return Status::Err(EntryError(entry, "must be between 1 and 8"));
    }
    config->hash_workers = static_cast<std::size_t>(value);
    return Status::Ok();
  }
  if (entry.key == "password.queue_capacity") {
    if (value < 1 || value > 4096) {
      return Status::Err(EntryError(entry, "must be between 1 and 4096"));
    }
    config->hash_queue_capacity = static_cast<std::size_t>(value);
    return Status::Ok();
  }
  if (entry.key == "token.bytes") {
    if (value < 16 || value > 64) {
      return Status::Err(EntryError(entry, "must be between 16 and 64"));
    }
    config->token_bytes = static_cast<std::size_t>(value);
    return Status::Ok();
  }
  if (entry.key == "login.max_attempts") {
    if (value < 1 || value > 1000) {
      return Status::Err(EntryError(entry, "must be between 1 and 1000"));
    }
    config->login_max_attempts = static_cast<std::uint32_t>(value);
    return Status::Ok();
  }
  if (entry.key == "login.window_seconds") {
    if (value < 1 || value > 24ull * 3600) {
      return Status::Err(EntryError(entry, "must be between 1 and 86400"));
    }
    config->login_window = std::chrono::seconds(value);
    return Status::Ok();
  }
  return Status::Err(EntryError(entry, "unknown key"));
}

}  // namespace

Result<IdentityConfig> LoadIdentityConfig(const std::filesystem::path& path) {
  auto entries = LoadKeyValueFile(path);
  if (!entries.ok()) {
    return Result<IdentityConfig>::Err(entries.error());
  }

  IdentityConfig config;
  for (const KeyValueEntry& entry : entries.value()) {
    const Status applied = Apply(entry, &config);
    if (!applied.ok()) {
      return Result<IdentityConfig>::Err(applied.error());
    }
  }
  return Result<IdentityConfig>::Ok(config);
}

}  // namespace identity
}  // namespace imagenote

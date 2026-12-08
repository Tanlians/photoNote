#include "platform/config/config_loader.h"

#include <cctype>
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>

#include "platform/config/app_config.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"

namespace imagenote {
namespace {

constexpr std::string_view kMysqlPasswordEnvVar = "IMAGENOTE_MYSQL_PASSWORD";
constexpr std::string_view kRedisPasswordEnvVar = "IMAGENOTE_REDIS_PASSWORD";

struct Entry {
  std::string key;
  std::string value;
  int line_number;
};

Error ConfigError(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid configuration", std::move(detail), ""};
}

Error EntryError(const Entry& entry, std::string reason) {
  return ConfigError("line " + std::to_string(entry.line_number) + ": " + entry.key + ": " +
                     std::move(reason));
}

Error FileError(const std::filesystem::path& path) {
  return Error{ErrorCode::kInvalidArgument, "cannot read configuration file", path.string(), ""};
}

Status ValidationError(std::string_view key, std::string reason) {
  return Status::Err(ConfigError(std::string(key) + ": " + std::move(reason)));
}

std::string_view Trim(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return text.substr(begin, end - begin);
}

bool StartsWith(std::string_view text, std::string_view prefix) {
  return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

bool ContainsWhitespaceOrControl(std::string_view text) {
  for (const char raw_byte : text) {
    const auto byte = static_cast<unsigned char>(raw_byte);
    if (std::isspace(byte) != 0 || std::iscntrl(byte) != 0) {
      return true;
    }
  }
  return false;
}

template <typename T>
Status RequireRange(const Entry& entry, T value, T minimum, T maximum) {
  if (value < minimum || value > maximum) {
    return Status::Err(EntryError(
        entry, "must be between " + std::to_string(minimum) + " and " + std::to_string(maximum)));
  }
  return Status::Ok();
}

Result<long long> ParseSigned(const Entry& entry) {
  long long value = 0;
  const char* const begin = entry.value.data();
  const char* const end = begin + entry.value.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end) {
    return Result<long long>::Err(EntryError(entry, "expected an integer"));
  }
  return Result<long long>::Ok(value);
}

Result<unsigned long long> ParseUnsigned(const Entry& entry) {
  unsigned long long value = 0;
  const char* const begin = entry.value.data();
  const char* const end = begin + entry.value.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end) {
    return Result<unsigned long long>::Err(EntryError(entry, "expected an integer"));
  }
  return Result<unsigned long long>::Ok(value);
}

Status ApplyEntry(const Entry& entry, AppConfig& config) {
  const std::string& key = entry.key;

  if (key == "mysql.password") {
    return Status::Err(EntryError(entry,
                                  "passwords must not be stored in the configuration file; "
                                  "set IMAGENOTE_MYSQL_PASSWORD instead"));
  }
  if (key == "redis.password") {
    return Status::Err(EntryError(entry,
                                  "passwords must not be stored in the configuration file; "
                                  "set IMAGENOTE_REDIS_PASSWORD instead"));
  }

  if (key == "server.port") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 65535);
    if (!range.ok()) {
      return range;
    }
    config.server.port = static_cast<uint16_t>(parsed.value());
    return Status::Ok();
  }
  if (key == "server.trusted_proxy_ip") {
    config.server.trusted_proxy_ip = entry.value;
    return Status::Ok();
  }
  if (key == "server.internal_port") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const long long value = parsed.value();
    if (value != -1 && (value < 1 || value > 65535)) {
      return Status::Err(EntryError(entry, "must be -1 or between 1 and 65535"));
    }
    config.server.internal_port = static_cast<int>(value);
    return Status::Ok();
  }
  if (key == "server.num_threads") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<long long>(entry, parsed.value(), 0, 1024);
    if (!range.ok()) {
      return range;
    }
    config.server.num_threads = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "server.max_concurrency") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<long long>(entry, parsed.value(), 0, 100000);
    if (!range.ok()) {
      return range;
    }
    config.server.max_concurrency = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "server.idle_timeout_sec") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const long long value = parsed.value();
    if (value != -1 && (value < 1 || value > 86400)) {
      return Status::Err(EntryError(entry, "must be -1 or between 1 and 86400"));
    }
    config.server.idle_timeout_sec = static_cast<int>(value);
    return Status::Ok();
  }
  if (key == "server.max_body_size") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1024, 67108864);
    if (!range.ok()) {
      return range;
    }
    config.server.max_body_size = static_cast<uint64_t>(parsed.value());
    return Status::Ok();
  }
  if (key == "server.pid_file") {
    config.server.pid_file = entry.value;
    return Status::Ok();
  }

  if (key == "mysql.host") {
    config.mysql.host = entry.value;
    return Status::Ok();
  }
  if (key == "mysql.port") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 65535);
    if (!range.ok()) {
      return range;
    }
    config.mysql.port = static_cast<uint16_t>(parsed.value());
    return Status::Ok();
  }
  if (key == "mysql.database") {
    config.mysql.database = entry.value;
    return Status::Ok();
  }
  if (key == "mysql.user") {
    config.mysql.user = entry.value;
    return Status::Ok();
  }
  if (key == "mysql.connection_type") {
    if (entry.value == "single") {
      return Status::Err(EntryError(entry, "single is not supported by brpc MySQL; use pooled"));
    }
    if (entry.value != "pooled") {
      return Status::Err(EntryError(entry, "must be pooled"));
    }
    config.mysql.connection_type = entry.value;
    return Status::Ok();
  }
  if (key == "mysql.timeout_ms") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<long long>(entry, parsed.value(), 1, 30000);
    if (!range.ok()) {
      return range;
    }
    config.mysql.timeout_ms = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "mysql.connect_timeout_ms") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<long long>(entry, parsed.value(), 1, 30000);
    if (!range.ok()) {
      return range;
    }
    config.mysql.connect_timeout_ms = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "mysql.charset") {
    config.mysql.charset = entry.value;
    return Status::Ok();
  }

  if (key == "redis.host") {
    config.redis.host = entry.value;
    return Status::Ok();
  }
  if (key == "redis.port") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 65535);
    if (!range.ok()) {
      return range;
    }
    config.redis.port = static_cast<uint16_t>(parsed.value());
    return Status::Ok();
  }
  if (key == "redis.timeout_ms") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<long long>(entry, parsed.value(), 1, 5000);
    if (!range.ok()) {
      return range;
    }
    config.redis.timeout_ms = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "redis.connect_timeout_ms") {
    const auto parsed = ParseSigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<long long>(entry, parsed.value(), 1, 5000);
    if (!range.ok()) {
      return range;
    }
    config.redis.connect_timeout_ms = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "redis.key_prefix") {
    config.redis.key_prefix = entry.value;
    return Status::Ok();
  }

  if (key == "storage.root") {
    config.storage.root = std::filesystem::path(entry.value);
    return Status::Ok();
  }
  if (key == "storage.public_base_url") {
    config.storage.public_base_url = entry.value;
    return Status::Ok();
  }
  if (key == "storage.max_object_bytes") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 104857600);
    if (!range.ok()) {
      return range;
    }
    config.storage.max_object_bytes = static_cast<uint64_t>(parsed.value());
    return Status::Ok();
  }
  if (key == "storage.worker_threads") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 8);
    if (!range.ok()) {
      return range;
    }
    config.storage.worker_threads = static_cast<std::size_t>(parsed.value());
    return Status::Ok();
  }
  if (key == "storage.queue_capacity") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 4096);
    if (!range.ok()) {
      return range;
    }
    config.storage.queue_capacity = static_cast<std::size_t>(parsed.value());
    return Status::Ok();
  }

  if (key == "maintenance.interval_seconds") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    if (parsed.value() != 0 && (parsed.value() < 60 || parsed.value() > 86400)) {
      return Status::Err(EntryError(entry, "must be 0 or between 60 and 86400"));
    }
    config.maintenance.interval_seconds = static_cast<int>(parsed.value());
    return Status::Ok();
  }
  if (key == "maintenance.orphan_media_age_seconds") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range =
        RequireRange<unsigned long long>(entry, parsed.value(), 60, 30ull * 24 * 3600);
    if (!range.ok()) {
      return range;
    }
    config.maintenance.orphan_media_age_seconds = parsed.value();
    return Status::Ok();
  }
  if (key == "maintenance.batch_size") {
    const auto parsed = ParseUnsigned(entry);
    if (!parsed.ok()) {
      return Status::Err(parsed.error());
    }
    const Status range = RequireRange<unsigned long long>(entry, parsed.value(), 1, 1000);
    if (!range.ok()) {
      return range;
    }
    config.maintenance.batch_size = static_cast<std::size_t>(parsed.value());
    return Status::Ok();
  }

  if (key == "log.level") {
    if (entry.value == "debug") {
      config.log.level = LogLevel::kDebug;
    } else if (entry.value == "info") {
      config.log.level = LogLevel::kInfo;
    } else if (entry.value == "warn") {
      config.log.level = LogLevel::kWarn;
    } else if (entry.value == "error") {
      config.log.level = LogLevel::kError;
    } else {
      return Status::Err(EntryError(entry, "must be debug, info, warn, or error"));
    }
    return Status::Ok();
  }
  if (key == "log.sink") {
    if (entry.value != "stderr") {
      return Status::Err(EntryError(entry, "must be stderr"));
    }
    config.log.sink = entry.value;
    return Status::Ok();
  }

  return Status::Err(EntryError(entry, "unknown configuration key"));
}

Status ValidateSemantics(const AppConfig& config) {
  if (config.server.internal_port >= 0 &&
      config.server.internal_port == static_cast<int>(config.server.port)) {
    return ValidationError("server.internal_port", "must differ from server.port");
  }
  if (config.mysql.host.empty()) {
    return ValidationError("mysql.host", "must not be empty");
  }
  if (config.mysql.database.empty()) {
    return ValidationError("mysql.database", "must not be empty");
  }
  if (config.mysql.user.empty()) {
    return ValidationError("mysql.user", "must not be empty");
  }
  if (config.mysql.connection_type != "pooled") {
    return ValidationError("mysql.connection_type", "must be pooled");
  }
  if (config.mysql.charset.empty()) {
    return ValidationError("mysql.charset", "must not be empty");
  }
  if (config.redis.host.empty()) {
    return ValidationError("redis.host", "must not be empty");
  }
  if (!config.redis.password.empty()) {
    return ValidationError("redis.password",
                           "must be empty in Phase 1 because Redis AUTH is not implemented; "
                           "leave IMAGENOTE_REDIS_PASSWORD unset");
  }
  if (config.redis.key_prefix.empty()) {
    return ValidationError("redis.key_prefix", "must not be empty");
  }
  if (config.redis.key_prefix.size() > 64) {
    return ValidationError("redis.key_prefix", "must be at most 64 characters");
  }
  if (ContainsWhitespaceOrControl(config.redis.key_prefix)) {
    return ValidationError("redis.key_prefix", "must not contain whitespace or control characters");
  }
  if (config.storage.root.empty()) {
    return ValidationError("storage.root", "must not be empty");
  }
  if (!StartsWith(config.storage.public_base_url, "http://") &&
      !StartsWith(config.storage.public_base_url, "https://")) {
    return ValidationError("storage.public_base_url", "must start with http:// or https://");
  }
  if (config.log.sink != "stderr") {
    return ValidationError("log.sink", "must be stderr");
  }
  return Status::Ok();
}

void ApplyEnvironment(const EnvLookup& env, AppConfig& config) {
  if (!env) {
    return;
  }
  if (const auto value = env(kMysqlPasswordEnvVar); value.has_value()) {
    config.mysql.password = *value;
  }
  if (const auto value = env(kRedisPasswordEnvVar); value.has_value()) {
    config.redis.password = *value;
  }
}

}  // namespace

Result<AppConfig> ConfigLoader::LoadFromFile(const std::filesystem::path& path,
                                             const EnvLookup& env) {
  std::ifstream input(path);
  if (!input) {
    return Result<AppConfig>::Err(FileError(path));
  }

  AppConfig config;
  std::unordered_map<std::string, int> seen_keys;
  std::string line;
  int line_number = 0;
  while (std::getline(input, line)) {
    ++line_number;
    const std::string_view trimmed = Trim(line);
    if (trimmed.empty() || trimmed.front() == '#') {
      continue;
    }

    const std::size_t separator = trimmed.find('=');
    if (separator == std::string_view::npos) {
      return Result<AppConfig>::Err(
          ConfigError("line " + std::to_string(line_number) + ": missing '='"));
    }

    Entry entry{std::string(Trim(trimmed.substr(0, separator))),
                std::string(Trim(trimmed.substr(separator + 1))), line_number};
    if (entry.key.empty()) {
      return Result<AppConfig>::Err(
          ConfigError("line " + std::to_string(line_number) + ": empty configuration key"));
    }

    const auto insertion = seen_keys.emplace(entry.key, line_number);
    if (!insertion.second) {
      return Result<AppConfig>::Err(ConfigError(
          "line " + std::to_string(line_number) + ": duplicate configuration key '" + entry.key +
          "' (first defined on line " + std::to_string(insertion.first->second) + ")"));
    }

    const Status applied = ApplyEntry(entry, config);
    if (!applied.ok()) {
      return Result<AppConfig>::Err(applied.error());
    }
  }
  if (input.bad()) {
    return Result<AppConfig>::Err(FileError(path));
  }

  ApplyEnvironment(env, config);

  const Status valid = ValidateSemantics(config);
  if (!valid.ok()) {
    return Result<AppConfig>::Err(valid.error());
  }
  return Result<AppConfig>::Ok(std::move(config));
}

}  // namespace imagenote

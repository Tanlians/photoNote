#ifndef IMAGENOTE_PLATFORM_CONFIG_CONFIG_LOADER_H_
#define IMAGENOTE_PLATFORM_CONFIG_CONFIG_LOADER_H_

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "platform/config/app_config.h"
#include "shared/result.h"

namespace imagenote {

// Looks up an environment variable. Returning nullopt means "not set".
using EnvLookup = std::function<std::optional<std::string>(std::string_view)>;

// Loads and validates an AppConfig from a key=value configuration file.
//
// Passwords must not appear in the file. They are read from
// IMAGENOTE_MYSQL_PASSWORD and IMAGENOTE_REDIS_PASSWORD through `env`; Redis
// AUTH is not implemented in Phase 1, so a non-empty Redis password is
// rejected.
class ConfigLoader {
 public:
  // Returns kInvalidArgument for missing/unreadable files, syntax errors,
  // unknown or duplicate keys, and invalid values. Error messages never
  // include password values.
  static Result<AppConfig> LoadFromFile(const std::filesystem::path& path, const EnvLookup& env);
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_CONFIG_CONFIG_LOADER_H_

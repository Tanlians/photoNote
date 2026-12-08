#ifndef IMAGENOTE_PLATFORM_REDIS_REDIS_CACHE_H_
#define IMAGENOTE_PLATFORM_REDIS_REDIS_CACHE_H_

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "platform/config/app_config.h"
#include "shared/logging.h"
#include "shared/ports/cache.h"
#include "shared/result.h"

namespace imagenote {

class RedisCache final : public ICache {
 public:
  static Result<std::unique_ptr<RedisCache>> Create(const RedisConfig& config, ILogger& logger);

  ~RedisCache() override;

  RedisCache(const RedisCache&) = delete;
  RedisCache& operator=(const RedisCache&) = delete;

  Result<std::optional<std::string>> Get(std::string_view key) override;
  Status Set(std::string_view key, std::string_view value, std::chrono::seconds ttl) override;
  Status Delete(std::string_view key) override;
  Result<std::uint64_t> Increment(std::string_view key, std::chrono::seconds ttl) override;
  Status Ping() override;

  static Result<std::string> BuildKey(std::string_view prefix, std::string_view logical_key);

 private:
  struct Impl;

  RedisCache(std::unique_ptr<Impl> impl, ILogger& logger);

  std::unique_ptr<Impl> impl_;
  ILogger& logger_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_REDIS_REDIS_CACHE_H_

#include "platform/redis/redis_cache.h"

#include <brpc/channel.h>
#include <brpc/redis.h>

#include <array>
#include <cctype>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace {

constexpr std::size_t kMaxKeyLength = 256;

Error CacheError(ErrorCode code, std::string message, std::string detail) {
  return Error{code, std::move(message), std::move(detail), ""};
}

}  // namespace

struct RedisCache::Impl {
  std::string prefix;
  brpc::Channel channel;

  Status Call(brpc::RedisRequest& request, brpc::RedisResponse* response) {
    brpc::Controller controller;
    channel.CallMethod(nullptr, &controller, &request, response, nullptr);
    if (controller.Failed()) {
      return Status::Err(
          CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis rpc failed"));
    }
    return Status::Ok();
  }
};

RedisCache::RedisCache(std::unique_ptr<Impl> impl, ILogger& logger)
    : impl_(std::move(impl)), logger_(logger) {
}

RedisCache::~RedisCache() = default;

Result<std::unique_ptr<RedisCache>> RedisCache::Create(const RedisConfig& config, ILogger& logger) {
  if (!config.password.empty()) {
    return Result<std::unique_ptr<RedisCache>>::Err(
        CacheError(ErrorCode::kInvalidArgument, "invalid redis configuration",
                   "Redis AUTH is not supported in Phase 1"));
  }

  auto impl = std::make_unique<Impl>();
  impl->prefix = config.key_prefix;

  brpc::ChannelOptions options;
  options.protocol = brpc::PROTOCOL_REDIS;
  options.connection_type = "pooled";
  options.timeout_ms = config.timeout_ms;
  options.connect_timeout_ms = config.connect_timeout_ms;
  options.max_retry = 0;

  if (impl->channel.Init(config.host.c_str(), config.port, &options) != 0) {
    return Result<std::unique_ptr<RedisCache>>::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis channel init failed"));
  }

  return Result<std::unique_ptr<RedisCache>>::Ok(
      std::unique_ptr<RedisCache>(new RedisCache(std::move(impl), logger)));
}

Result<std::string> RedisCache::BuildKey(std::string_view prefix, std::string_view logical_key) {
  if (logical_key.empty()) {
    return Result<std::string>::Err(
        CacheError(ErrorCode::kInvalidArgument, "invalid cache key", "empty logical key"));
  }

  std::string key;
  key.reserve(prefix.size() + logical_key.size());
  key.append(prefix);
  key.append(logical_key);

  if (key.size() > kMaxKeyLength) {
    return Result<std::string>::Err(
        CacheError(ErrorCode::kInvalidArgument, "invalid cache key", "key exceeds 256 bytes"));
  }
  for (const char raw_byte : key) {
    const auto byte = static_cast<unsigned char>(raw_byte);
    if (std::isspace(byte) != 0 || std::iscntrl(byte) != 0) {
      return Result<std::string>::Err(CacheError(ErrorCode::kInvalidArgument, "invalid cache key",
                                                 "key contains whitespace or control characters"));
    }
  }
  return Result<std::string>::Ok(std::move(key));
}

Result<std::optional<std::string>> RedisCache::Get(std::string_view key) {
  auto full_key = BuildKey(impl_->prefix, key);
  if (!full_key.ok()) {
    return Result<std::optional<std::string>>::Err(full_key.error());
  }

  const std::array<butil::StringPiece, 2> parts{
      butil::StringPiece("GET"),
      butil::StringPiece(full_key.value().data(), full_key.value().size())};
  brpc::RedisRequest request;
  if (!request.AddCommandByComponents(parts.data(), parts.size())) {
    return Result<std::optional<std::string>>::Err(
        CacheError(ErrorCode::kInternal, "cache error", "failed to build redis command"));
  }

  brpc::RedisResponse response;
  const Status called = impl_->Call(request, &response);
  if (!called.ok()) {
    return Result<std::optional<std::string>>::Err(called.error());
  }
  if (response.reply_size() == 0) {
    return Result<std::optional<std::string>>::Err(
        CacheError(ErrorCode::kInternal, "cache error", "empty redis reply"));
  }

  const brpc::RedisReply& reply = response.reply(0);
  if (reply.is_nil()) {
    return Result<std::optional<std::string>>::Ok(std::nullopt);
  }
  if (reply.is_error()) {
    return Result<std::optional<std::string>>::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis error reply"));
  }
  if (!reply.is_string()) {
    return Result<std::optional<std::string>>::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "unexpected redis reply"));
  }
  return Result<std::optional<std::string>>::Ok(reply.data().as_string());
}

Status RedisCache::Set(std::string_view key, std::string_view value, std::chrono::seconds ttl) {
  if (ttl.count() <= 0) {
    return Status::Err(
        CacheError(ErrorCode::kInvalidArgument, "invalid cache TTL", "TTL must be positive"));
  }
  auto full_key = BuildKey(impl_->prefix, key);
  if (!full_key.ok()) {
    return Status::Err(full_key.error());
  }
  const std::string ttl_string = std::to_string(ttl.count());

  const std::array<butil::StringPiece, 4> parts{
      butil::StringPiece("SETEX"),
      butil::StringPiece(full_key.value().data(), full_key.value().size()),
      butil::StringPiece(ttl_string.data(), ttl_string.size()),
      butil::StringPiece(value.data(), value.size())};
  brpc::RedisRequest request;
  if (!request.AddCommandByComponents(parts.data(), parts.size())) {
    return Status::Err(
        CacheError(ErrorCode::kInternal, "cache error", "failed to build redis command"));
  }

  brpc::RedisResponse response;
  const Status called = impl_->Call(request, &response);
  if (!called.ok()) {
    return called;
  }
  if (response.reply_size() == 0) {
    return Status::Err(CacheError(ErrorCode::kInternal, "cache error", "empty redis reply"));
  }
  const brpc::RedisReply& reply = response.reply(0);
  if (reply.is_error()) {
    return Status::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis error reply"));
  }
  if (!reply.is_string() || reply.data().as_string() != "OK") {
    return Status::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "unexpected redis reply"));
  }
  return Status::Ok();
}

Status RedisCache::Delete(std::string_view key) {
  auto full_key = BuildKey(impl_->prefix, key);
  if (!full_key.ok()) {
    return Status::Err(full_key.error());
  }

  const std::array<butil::StringPiece, 2> parts{
      butil::StringPiece("DEL"),
      butil::StringPiece(full_key.value().data(), full_key.value().size())};
  brpc::RedisRequest request;
  if (!request.AddCommandByComponents(parts.data(), parts.size())) {
    return Status::Err(
        CacheError(ErrorCode::kInternal, "cache error", "failed to build redis command"));
  }

  brpc::RedisResponse response;
  const Status called = impl_->Call(request, &response);
  if (!called.ok()) {
    return called;
  }
  if (response.reply_size() == 0) {
    return Status::Err(CacheError(ErrorCode::kInternal, "cache error", "empty redis reply"));
  }
  const brpc::RedisReply& reply = response.reply(0);
  if (reply.is_error()) {
    return Status::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis error reply"));
  }
  if (!reply.is_integer()) {
    return Status::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "unexpected redis reply"));
  }
  return Status::Ok();
}

Result<std::uint64_t> RedisCache::Increment(std::string_view key, std::chrono::seconds ttl) {
  if (ttl.count() <= 0) {
    return Result<std::uint64_t>::Err(
        CacheError(ErrorCode::kInvalidArgument, "invalid cache TTL", "TTL must be positive"));
  }
  auto full_key = BuildKey(impl_->prefix, key);
  if (!full_key.ok()) {
    return Result<std::uint64_t>::Err(full_key.error());
  }
  const std::string ttl_string = std::to_string(ttl.count());
  // INCR and EXPIRE must be atomic; otherwise a crash between the two commands
  // can leave a permanently locked rate-limit key.
  constexpr char kScript[] =
      "local current = redis.call('INCR', KEYS[1])\n"
      "if current == 1 then redis.call('EXPIRE', KEYS[1], ARGV[1]) end\n"
      "return current";

  const std::array<butil::StringPiece, 5> parts{
      butil::StringPiece("EVAL"), butil::StringPiece(kScript, sizeof(kScript) - 1),
      butil::StringPiece("1"), butil::StringPiece(full_key.value().data(), full_key.value().size()),
      butil::StringPiece(ttl_string.data(), ttl_string.size())};
  brpc::RedisRequest request;
  if (!request.AddCommandByComponents(parts.data(), parts.size())) {
    return Result<std::uint64_t>::Err(
        CacheError(ErrorCode::kInternal, "cache error", "failed to build redis command"));
  }

  brpc::RedisResponse response;
  const Status called = impl_->Call(request, &response);
  if (!called.ok()) {
    return Result<std::uint64_t>::Err(called.error());
  }
  if (response.reply_size() == 0) {
    return Result<std::uint64_t>::Err(
        CacheError(ErrorCode::kInternal, "cache error", "empty redis reply"));
  }
  const brpc::RedisReply& reply = response.reply(0);
  if (reply.is_error()) {
    return Result<std::uint64_t>::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis error reply"));
  }
  if (!reply.is_integer() || reply.integer() < 0) {
    return Result<std::uint64_t>::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "unexpected redis reply"));
  }
  return Result<std::uint64_t>::Ok(static_cast<std::uint64_t>(reply.integer()));
}

Status RedisCache::Ping() {
  const std::array<butil::StringPiece, 1> parts{butil::StringPiece("PING")};
  brpc::RedisRequest request;
  if (!request.AddCommandByComponents(parts.data(), parts.size())) {
    return Status::Err(
        CacheError(ErrorCode::kInternal, "cache error", "failed to build redis command"));
  }

  brpc::RedisResponse response;
  const Status called = impl_->Call(request, &response);
  if (!called.ok()) {
    return called;
  }
  if (response.reply_size() == 0) {
    return Status::Err(CacheError(ErrorCode::kInternal, "cache error", "empty redis reply"));
  }
  const brpc::RedisReply& reply = response.reply(0);
  if (reply.is_error() || !reply.is_string() || reply.data().as_string() != "PONG") {
    return Status::Err(
        CacheError(ErrorCode::kUnavailable, "cache unavailable", "redis ping failed"));
  }
  return Status::Ok();
}

}  // namespace imagenote

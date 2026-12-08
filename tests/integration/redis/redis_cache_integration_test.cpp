#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "platform/config/app_config.h"
#include "platform/redis/redis_cache.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"

namespace imagenote {
namespace {

class NoopLogger final : public ILogger {
 public:
  bool Enabled(LogLevel) const override {
    return false;
  }
  void Log(LogLevel, std::string_view, std::initializer_list<LogField>) override {
  }
};

RedisConfig Config(uint16_t port = 6379, std::string prefix = "imagenote:test:") {
  RedisConfig config;
  config.host = "127.0.0.1";
  config.port = port;
  config.timeout_ms = 500;
  config.connect_timeout_ms = 500;
  config.key_prefix = std::move(prefix);
  return config;
}

class RedisCacheIntegrationTest : public ::testing::Test {
 protected:
  void SetUp() override {
    auto created = RedisCache::Create(Config(), logger_);
    ASSERT_TRUE(created.ok()) << created.error().detail;
    cache_ = std::move(created).value();
    ASSERT_TRUE(cache_->Ping().ok());
  }

  NoopLogger logger_;
  std::unique_ptr<RedisCache> cache_;
};

TEST_F(RedisCacheIntegrationTest, SetGetDeleteRoundTrip) {
  ASSERT_TRUE(cache_->Set("roundtrip", "value", std::chrono::seconds(30)).ok());

  auto value = cache_->Get("roundtrip");
  ASSERT_TRUE(value.ok()) << value.error().detail;
  ASSERT_TRUE(value.value().has_value());
  EXPECT_EQ(*value.value(), "value");

  ASSERT_TRUE(cache_->Delete("roundtrip").ok());
  auto missing = cache_->Get("roundtrip");
  ASSERT_TRUE(missing.ok());
  EXPECT_FALSE(missing.value().has_value());

  EXPECT_TRUE(cache_->Delete("roundtrip").ok());
}

TEST_F(RedisCacheIntegrationTest, TtlExpiresEntry) {
  ASSERT_TRUE(cache_->Set("ttl", "value", std::chrono::seconds(1)).ok());
  EXPECT_TRUE(cache_->Get("ttl").value().has_value());
  std::this_thread::sleep_for(std::chrono::milliseconds(1200));
  auto expired = cache_->Get("ttl");
  ASSERT_TRUE(expired.ok());
  EXPECT_FALSE(expired.value().has_value());
  cache_->Delete("ttl");
}

TEST_F(RedisCacheIntegrationTest, IncrementIsAtomicAndExpires) {
  ASSERT_TRUE(cache_->Delete("counter").ok());

  auto first = cache_->Increment("counter", std::chrono::seconds(1));
  ASSERT_TRUE(first.ok()) << first.error().detail;
  EXPECT_EQ(first.value(), 1u);
  auto second = cache_->Increment("counter", std::chrono::seconds(1));
  ASSERT_TRUE(second.ok());
  EXPECT_EQ(second.value(), 2u);

  std::this_thread::sleep_for(std::chrono::milliseconds(1200));
  auto expired = cache_->Increment("counter", std::chrono::seconds(30));
  ASSERT_TRUE(expired.ok());
  EXPECT_EQ(expired.value(), 1u);

  cache_->Delete("counter");
}

TEST_F(RedisCacheIntegrationTest, PrefixesAreIsolated) {
  auto other_created = RedisCache::Create(Config(6379, "imagenote:other:"), logger_);
  ASSERT_TRUE(other_created.ok());
  auto other = std::move(other_created).value();

  ASSERT_TRUE(cache_->Set("shared", "one", std::chrono::seconds(30)).ok());
  ASSERT_TRUE(other->Set("shared", "two", std::chrono::seconds(30)).ok());

  EXPECT_EQ(*cache_->Get("shared").value(), "one");
  EXPECT_EQ(*other->Get("shared").value(), "two");

  cache_->Delete("shared");
  other->Delete("shared");
}

TEST_F(RedisCacheIntegrationTest, UnavailableServerReturnsErrors) {
  auto created = RedisCache::Create(Config(6390), logger_);
  ASSERT_TRUE(created.ok()) << created.error().detail;
  auto unavailable = std::move(created).value();

  EXPECT_FALSE(unavailable->Ping().ok());
  const auto value = unavailable->Get("key");
  ASSERT_FALSE(value.ok());
  EXPECT_EQ(value.error().code, ErrorCode::kUnavailable);
  EXPECT_FALSE(unavailable->Set("key", "value", std::chrono::seconds(1)).ok());
  const auto incremented = unavailable->Increment("key", std::chrono::seconds(1));
  ASSERT_FALSE(incremented.ok());
  EXPECT_EQ(incremented.error().code, ErrorCode::kUnavailable);
}

TEST_F(RedisCacheIntegrationTest, ConcurrentOperationsDoNotCrash) {
  constexpr int kThreads = 8;
  constexpr int kPerThread = 50;
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int thread_index = 0; thread_index < kThreads; ++thread_index) {
    threads.emplace_back([&, thread_index]() {
      for (int item = 0; item < kPerThread; ++item) {
        const std::string key =
            "concurrent:" + std::to_string(thread_index) + ":" + std::to_string(item);
        if (!cache_->Set(key, "value", std::chrono::seconds(30)).ok()) {
          ++failures;
          continue;
        }
        const auto value = cache_->Get(key);
        if (!value.ok() || !value.value().has_value() || *value.value() != "value") {
          ++failures;
        }
        if (!cache_->Delete(key).ok()) {
          ++failures;
        }
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }
  EXPECT_EQ(failures.load(), 0);
}

}  // namespace
}  // namespace imagenote

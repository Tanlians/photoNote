#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "modules/identity/config/identity_config.h"
#include "modules/identity/infrastructure/base64url.h"
#include "modules/identity/infrastructure/cache_login_rate_limiter.h"
#include "modules/identity/infrastructure/openssl_password_hasher.h"
#include "modules/identity/infrastructure/secure_token_generator.h"
#include "platform/executor/task_executor.h"
#include "support/fake_cache.h"
#include "support/fake_random.h"
#include "support/temp_dir.h"

namespace imagenote {
namespace identity {
namespace {

TEST(IdentityBase64UrlTest, RoundTripsArbitraryBytes) {
  std::string bytes;
  for (int i = 0; i < 256; ++i) {
    bytes.push_back(static_cast<char>(i));
  }
  const std::string encoded = internal::EncodeBase64Url(bytes);
  EXPECT_EQ(encoded.find('='), std::string::npos);
  auto decoded = internal::DecodeBase64Url(encoded);
  ASSERT_TRUE(decoded.ok());
  EXPECT_EQ(decoded.value(), bytes);
}

TEST(IdentityTokenGeneratorTest, GeneratesOpaqueTokenAndPersistableHash) {
  FakeRandom random(7);
  SecureTokenGenerator generator(random, 32);
  auto pair = generator.Generate();
  ASSERT_TRUE(pair.ok()) << pair.error().detail;
  EXPECT_EQ(pair.value().token.size(), 43u);
  EXPECT_EQ(pair.value().token.find('='), std::string::npos);
  EXPECT_EQ(pair.value().hash.size(), 64u);
  EXPECT_NE(pair.value().hash, pair.value().token);

  auto hash = generator.Hash(pair.value().token);
  ASSERT_TRUE(hash.ok());
  EXPECT_EQ(hash.value(), pair.value().hash);
}

TEST(IdentityPasswordHasherTest, HashesAndVerifiesWithoutBlockingCallerThread) {
  TaskExecutor executor(1, 8);
  FakeRandom random(9);
  OpenSslPasswordHasher hasher(executor, random, 1000);

  auto encoded = hasher.Hash("correct horse battery staple");
  ASSERT_TRUE(encoded.ok()) << encoded.error().detail;
  EXPECT_EQ(encoded.value().find("pbkdf2-sha256$1000$"), 0u);
  EXPECT_EQ(encoded.value().find("correct horse battery staple"), std::string::npos);

  auto correct = hasher.Verify("correct horse battery staple", encoded.value());
  ASSERT_TRUE(correct.ok());
  EXPECT_TRUE(correct.value());
  auto wrong = hasher.Verify("wrong password", encoded.value());
  ASSERT_TRUE(wrong.ok());
  EXPECT_FALSE(wrong.value());
  auto malformed = hasher.Verify("correct horse battery staple", "not-a-hash");
  ASSERT_TRUE(malformed.ok());
  EXPECT_FALSE(malformed.value());
  executor.Shutdown();
}

TEST(IdentityConfigTest, LoadsValuesAndRejectsUnknownKeys) {
  TempDir dir;
  const auto path = dir.WriteFile("identity.conf",
                                  "session.ttl_seconds=3600\n"
                                  "password.iterations=2000\n"
                                  "password.hash_workers=3\n"
                                  "password.queue_capacity=7\n"
                                  "token.bytes=24\n"
                                  "login.max_attempts=3\n"
                                  "login.window_seconds=60\n");
  auto config = LoadIdentityConfig(path);
  ASSERT_TRUE(config.ok()) << config.error().detail;
  EXPECT_EQ(config.value().session_ttl, std::chrono::seconds(3600));
  EXPECT_EQ(config.value().password_hash_iterations, 2000u);
  EXPECT_EQ(config.value().hash_workers, 3u);
  EXPECT_EQ(config.value().hash_queue_capacity, 7u);
  EXPECT_EQ(config.value().token_bytes, 24u);
  EXPECT_EQ(config.value().login_max_attempts, 3u);
  EXPECT_EQ(config.value().login_window, std::chrono::seconds(60));

  const auto bad = dir.WriteFile("bad.conf", "unknown.key=1\n");
  auto rejected = LoadIdentityConfig(bad);
  ASSERT_FALSE(rejected.ok());
  EXPECT_EQ(rejected.error().code, ErrorCode::kInvalidArgument);

  const auto bad_limit = dir.WriteFile("bad_limit.conf", "login.max_attempts=0\n");
  auto rejected_limit = LoadIdentityConfig(bad_limit);
  ASSERT_FALSE(rejected_limit.ok());
  EXPECT_EQ(rejected_limit.error().code, ErrorCode::kInvalidArgument);
}

TEST(IdentityLoginRateLimiterTest, LimitsAttemptsAndResetsAfterSuccess) {
  FakeCache cache;
  CacheLoginRateLimiter limiter(cache, 2, std::chrono::seconds(60));
  const LoginAttempt attempt{"alice", "127.0.0.1"};

  auto first = limiter.AllowAttempt(attempt);
  ASSERT_TRUE(first.ok()) << first.error().detail;
  EXPECT_TRUE(first.value());
  auto second = limiter.AllowAttempt(attempt);
  ASSERT_TRUE(second.ok());
  EXPECT_TRUE(second.value());
  auto third = limiter.AllowAttempt(attempt);
  ASSERT_TRUE(third.ok());
  EXPECT_FALSE(third.value());

  ASSERT_TRUE(limiter.Reset(attempt).ok());
  auto after_reset = limiter.AllowAttempt(attempt);
  ASSERT_TRUE(after_reset.ok());
  EXPECT_TRUE(after_reset.value());

  // Different usernames and IPs get independent buckets.
  auto other_user = limiter.AllowAttempt(LoginAttempt{"bob", "127.0.0.1"});
  auto other_ip = limiter.AllowAttempt(LoginAttempt{"alice", "127.0.0.2"});
  ASSERT_TRUE(other_user.ok());
  ASSERT_TRUE(other_ip.ok());
  EXPECT_TRUE(other_user.value());
  EXPECT_TRUE(other_ip.value());
}

TEST(IdentityLoginRateLimiterTest, FailsClosedWhenCacheUnavailable) {
  FakeCache cache;
  cache.SetFail(true);
  CacheLoginRateLimiter limiter(cache, 5, std::chrono::seconds(60));

  auto allowed = limiter.AllowAttempt(LoginAttempt{"alice", "127.0.0.1"});
  ASSERT_FALSE(allowed.ok());
  EXPECT_EQ(allowed.error().code, ErrorCode::kUnavailable);
  EXPECT_FALSE(limiter.Reset(LoginAttempt{"alice", "127.0.0.1"}).ok());
}

}  // namespace
}  // namespace identity
}  // namespace imagenote

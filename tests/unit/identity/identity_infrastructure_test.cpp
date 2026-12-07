#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "modules/identity/config/identity_config.h"
#include "modules/identity/infrastructure/base64url.h"
#include "modules/identity/infrastructure/openssl_password_hasher.h"
#include "modules/identity/infrastructure/secure_token_generator.h"
#include "platform/executor/task_executor.h"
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
                                  "token.bytes=24\n");
  auto config = LoadIdentityConfig(path);
  ASSERT_TRUE(config.ok()) << config.error().detail;
  EXPECT_EQ(config.value().session_ttl, std::chrono::seconds(3600));
  EXPECT_EQ(config.value().password_hash_iterations, 2000u);
  EXPECT_EQ(config.value().hash_workers, 3u);
  EXPECT_EQ(config.value().hash_queue_capacity, 7u);
  EXPECT_EQ(config.value().token_bytes, 24u);

  const auto bad = dir.WriteFile("bad.conf", "unknown.key=1\n");
  auto rejected = LoadIdentityConfig(bad);
  ASSERT_FALSE(rejected.ok());
  EXPECT_EQ(rejected.error().code, ErrorCode::kInvalidArgument);
}

}  // namespace
}  // namespace identity
}  // namespace imagenote

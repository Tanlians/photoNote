#include <gtest/gtest.h>

#include <string>

#include "platform/redis/redis_cache.h"
#include "shared/error.h"

namespace imagenote {
namespace {

TEST(RedisKeyTest, PrefixesLogicalKey) {
  const auto key = RedisCache::BuildKey("imagenote:test:", "note:42");
  ASSERT_TRUE(key.ok());
  EXPECT_EQ(key.value(), "imagenote:test:note:42");
}

TEST(RedisKeyTest, RejectsEmptyLogicalKey) {
  const auto key = RedisCache::BuildKey("imagenote:test:", "");
  EXPECT_FALSE(key.ok());
  EXPECT_EQ(key.error().code, ErrorCode::kInvalidArgument);
}

TEST(RedisKeyTest, RejectsWhitespaceAndControlCharacters) {
  EXPECT_FALSE(RedisCache::BuildKey("imagenote:test:", "note 42").ok());
  EXPECT_FALSE(RedisCache::BuildKey("imagenote:test:", "note\n42").ok());
  EXPECT_FALSE(RedisCache::BuildKey("imagenote:test:", "note\t42").ok());
}

TEST(RedisKeyTest, RejectsKeysLongerThan256Bytes) {
  const auto key = RedisCache::BuildKey("imagenote:test:", std::string(300, 'a'));
  EXPECT_FALSE(key.ok());
  EXPECT_EQ(key.error().code, ErrorCode::kInvalidArgument);
}

}  // namespace
}  // namespace imagenote

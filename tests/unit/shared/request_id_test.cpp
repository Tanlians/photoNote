#include "shared/observability/request_id.h"

#include <gtest/gtest.h>

#include <string>
#include <unordered_set>

#include "shared/request_context.h"
#include "support/fake_random.h"

namespace imagenote {
namespace {

TEST(RequestIdGeneratorTest, GenerateReturns32LowercaseHexCharacters) {
  FakeRandom random;
  RequestIdGenerator generator(random);

  const std::string id = generator.Generate();
  ASSERT_EQ(id.size(), 32u);
  for (char c : id) {
    const bool is_lower_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    EXPECT_TRUE(is_lower_hex) << c;
  }
}

TEST(RequestIdGeneratorTest, IsValidAcceptsHeaderSafeCharacters) {
  EXPECT_TRUE(RequestIdGenerator::IsValid("abc"));
  EXPECT_TRUE(RequestIdGenerator::IsValid("A-Z_0.9-"));
  EXPECT_TRUE(RequestIdGenerator::IsValid(std::string(64, 'a')));

  FakeRandom random;
  RequestIdGenerator generator(random);
  EXPECT_TRUE(RequestIdGenerator::IsValid(generator.Generate()));
}

TEST(RequestIdGeneratorTest, IsValidRejectsMalformedIds) {
  EXPECT_FALSE(RequestIdGenerator::IsValid(""));
  EXPECT_FALSE(RequestIdGenerator::IsValid(std::string(65, 'a')));
  EXPECT_FALSE(RequestIdGenerator::IsValid("with space"));
  EXPECT_FALSE(RequestIdGenerator::IsValid("slash/id"));
  EXPECT_FALSE(RequestIdGenerator::IsValid("newline\n"));
  EXPECT_FALSE(RequestIdGenerator::IsValid("colon:id"));
  EXPECT_FALSE(RequestIdGenerator::IsValid("semi;id"));
  EXPECT_FALSE(RequestIdGenerator::IsValid("\xC3\xA9"));
}

TEST(RequestIdGeneratorTest, GenerateReturnsEmptyWhenRandomFails) {
  FakeRandom random;
  random.SetFail(true);
  RequestIdGenerator generator(random);

  EXPECT_TRUE(generator.Generate().empty());
}

TEST(RequestIdGeneratorTest, TenThousandGeneratedIdsAreUnique) {
  FakeRandom random;
  RequestIdGenerator generator(random);

  std::unordered_set<std::string> ids;
  ids.reserve(10000);
  for (int i = 0; i < 10000; ++i) {
    const std::string id = generator.Generate();
    ASSERT_EQ(id.size(), 32u) << "iteration " << i;
    ASSERT_TRUE(ids.insert(id).second) << "duplicate id: " << id;
  }
  EXPECT_EQ(ids.size(), 10000u);
}

TEST(RequestIdGeneratorTest, GeneratedIdFlowsIntoRequestContext) {
  FakeRandom random;
  RequestIdGenerator generator(random);

  RequestContext context;
  context.request_id = generator.Generate();
  ASSERT_TRUE(RequestIdGenerator::IsValid(context.request_id));
}

}  // namespace
}  // namespace imagenote

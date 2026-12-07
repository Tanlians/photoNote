#include <gtest/gtest.h>

#include <string>

#include "modules/interaction/domain/comment.h"
#include "shared/error.h"

namespace imagenote {
namespace interaction {
namespace {

TEST(InteractionDomainTest, NormalizesCommentContent) {
  auto content = NormalizeCommentContent("  nice\ncomment  ");
  ASSERT_TRUE(content.ok());
  EXPECT_EQ(content.value(), "nice\ncomment");

  EXPECT_FALSE(NormalizeCommentContent("   ").ok());
  EXPECT_FALSE(NormalizeCommentContent(std::string(1001, 'a')).ok());

  std::string with_nul = "hello";
  with_nul.push_back('\0');
  EXPECT_FALSE(NormalizeCommentContent(with_nul).ok());
}

}  // namespace
}  // namespace interaction
}  // namespace imagenote

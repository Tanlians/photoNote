#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/domain/note_cursor.h"
#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

TEST(NoteDomainTest, NormalizesTitleAndContent) {
  auto title = NormalizeTitle("  A note  ");
  ASSERT_TRUE(title.ok());
  EXPECT_EQ(title.value(), "A note");

  EXPECT_FALSE(NormalizeTitle("   ").ok());
  EXPECT_FALSE(NormalizeTitle(std::string(121, 'a')).ok());
  EXPECT_FALSE(NormalizeTitle("bad\ncontrol").ok());

  EXPECT_TRUE(ValidateContent("").ok());
  EXPECT_TRUE(ValidateContent("line1\nline2\tvalue").ok());
  EXPECT_FALSE(ValidateContent(std::string(10001, 'a')).ok());
  std::string with_nul = "abc";
  with_nul.push_back('\0');
  EXPECT_FALSE(ValidateContent(with_nul).ok());
}

TEST(NoteDomainTest, ValidatesOrderedUniqueMediaIds) {
  auto ids = NormalizeMediaIds({3, 1, 2});
  ASSERT_TRUE(ids.ok());
  EXPECT_EQ(ids.value(), std::vector<std::uint64_t>({3, 1, 2}));

  EXPECT_FALSE(NormalizeMediaIds({1, 1}).ok());
  EXPECT_FALSE(NormalizeMediaIds({0}).ok());
  EXPECT_FALSE(NormalizeMediaIds({1, 2, 3, 4, 5, 6, 7, 8, 9, 10}).ok());
}

TEST(NoteDomainTest, EncodesAndDecodesCursor) {
  NoteCursor cursor;
  cursor.created_at = std::chrono::system_clock::time_point{std::chrono::seconds{1796032800}};
  cursor.id = 42;
  const std::string encoded = EncodeNoteCursor(cursor);
  EXPECT_EQ(encoded, "1796032800:42");

  auto decoded = DecodeNoteCursor(encoded);
  ASSERT_TRUE(decoded.ok());
  EXPECT_EQ(decoded.value().created_at, cursor.created_at);
  EXPECT_EQ(decoded.value().id, 42u);

  EXPECT_FALSE(DecodeNoteCursor("").ok());
  EXPECT_FALSE(DecodeNoteCursor("abc:1").ok());
  EXPECT_FALSE(DecodeNoteCursor("1:0").ok());
  EXPECT_FALSE(DecodeNoteCursor("1:2:3").ok());
}

}  // namespace
}  // namespace note
}  // namespace imagenote

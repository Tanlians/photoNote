#include "shared/types/object_key.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "shared/error.h"
#include "shared/result.h"
#include "support/fake_random.h"

namespace imagenote {
namespace {

constexpr std::string_view kValidKey = "01/23/0123456789abcdef0123456789ab";

TEST(ObjectKeyTest, GenerateProducesCanonicalLowercaseHexKey) {
  FakeRandom random;
  for (int i = 0; i < 100; ++i) {
    const auto result = ObjectKey::Generate(random);
    ASSERT_TRUE(result.ok()) << "iteration " << i;
    const std::string& key = result.value().value();
    ASSERT_EQ(key.size(), 34u);
    EXPECT_EQ(key[2], '/');
    EXPECT_EQ(key[5], '/');
    for (size_t pos = 0; pos < key.size(); ++pos) {
      if (pos == 2 || pos == 5) {
        continue;
      }
      const char c = key[pos];
      const bool is_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
      EXPECT_TRUE(is_hex) << "unexpected character at position " << pos;
    }
    EXPECT_TRUE(ObjectKey::Parse(key).ok());
  }
}

TEST(ObjectKeyTest, ParseAcceptsCanonicalKey) {
  const auto result = ObjectKey::Parse(kValidKey);
  ASSERT_TRUE(result.ok());
  EXPECT_EQ(result.value().value(), kValidKey);
}

TEST(ObjectKeyTest, ParseRejectsInvalidKeys) {
  const std::string valid(kValidKey);

  std::string with_uppercase = valid;
  with_uppercase[7] = 'A';

  std::string with_backslash = valid;
  with_backslash[2] = '\\';

  std::string with_nul = valid;
  with_nul[10] = '\0';

  const std::string cases[] = {
      "",
      "0123456789abcdef0123456789abcdef",     // no separators
      "01/23/0123456789abcdef0123456789a",    // 33 characters
      "01/23/0123456789abcdef0123456789abc",  // 35 characters
      "01/23/0123456789abcdef0123456789a/",   // trailing slash
      "01/23/45/0123456789abcdef01234567",    // extra segment
      "012/3/0123456789abcdef0123456789",     // wrong segment sizes
      "../23/0123456789abcdef0123456789ab",   // dot-dot first segment
      "01/../0123456789abcdef0123456789ab",   // dot-dot middle segment
      ".1/23/0123456789abcdef0123456789ab",   // leading dot
      "01/2./0123456789abcdef0123456789ab",   // trailing dot
      "01/23/....456789abcdef0123456789ab",   // dots in filename
      with_uppercase,
      with_backslash,
      with_nul,
  };

  for (const std::string& candidate : cases) {
    const auto result = ObjectKey::Parse(candidate);
    EXPECT_FALSE(result.ok()) << "candidate length: " << candidate.size();
    if (!result.ok()) {
      EXPECT_EQ(result.error().code, ErrorCode::kInvalidArgument);
    }
  }
}

TEST(ObjectKeyTest, GeneratePropagatesRandomFailure) {
  FakeRandom random;
  random.SetFail(true);
  const auto result = ObjectKey::Generate(random);
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kUnavailable);
}

}  // namespace
}  // namespace imagenote

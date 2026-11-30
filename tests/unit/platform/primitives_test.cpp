#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <string>

#include "platform/crypto/openssl_random.h"
#include "platform/crypto/sha256.h"
#include "platform/time/system_clock.h"
#include "support/temp_dir.h"

namespace imagenote {
namespace {

TEST(Sha256Test, MatchesKnownVectorForAbc) {
  EXPECT_EQ(Sha256Hex("abc"),
            "ba7816bf8f01cfea414140de5dae2223"
            "b00361a396177a9cb410ff61f20015ad");
}

TEST(Sha256Test, MatchesKnownVectorForEmptyInput) {
  EXPECT_EQ(Sha256Hex(""),
            "e3b0c44298fc1c149afbf4c8996fb924"
            "27ae41e4649b934ca495991b7852b855");
}

TEST(Sha256Test, ProducesSixtyFourLowercaseHexCharacters) {
  const std::string digest = Sha256Hex("ImageNote");
  ASSERT_EQ(digest.size(), 64u);
  for (char c : digest) {
    const bool is_lower_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    EXPECT_TRUE(is_lower_hex) << c;
  }
}

TEST(OpenSslRandomTest, ZeroBytesReturnsEmptyOk) {
  OpenSslRandom random;
  const auto result = random.Bytes(0);
  ASSERT_TRUE(result.ok());
  EXPECT_TRUE(result.value().empty());
}

TEST(OpenSslRandomTest, SixteenBytesAreReturnedAndCallsDiffer) {
  OpenSslRandom random;
  const auto first = random.Bytes(16);
  const auto second = random.Bytes(16);
  ASSERT_TRUE(first.ok());
  ASSERT_TRUE(second.ok());
  EXPECT_EQ(first.value().size(), 16u);
  EXPECT_EQ(second.value().size(), 16u);
  EXPECT_NE(first.value(), second.value());
}

TEST(SystemClockTest, ReturnsCurrentSystemTime) {
  SystemClock clock;
  const auto before = std::chrono::system_clock::now();
  const auto now = clock.Now();
  const auto after = std::chrono::system_clock::now();

  EXPECT_GE(now, before);
  EXPECT_LE(now, after);
}

TEST(TempDirTest, RemovesDirectoryOnDestruction) {
  std::filesystem::path path;
  {
    TempDir dir;
    path = dir.path();
    ASSERT_TRUE(std::filesystem::is_directory(path));

    const std::filesystem::path file = dir.WriteFile("sample.conf", "key=value\n");
    ASSERT_TRUE(std::filesystem::exists(file));
    EXPECT_EQ(file.parent_path(), path);
  }
  EXPECT_FALSE(std::filesystem::exists(path));
}

TEST(TempDirTest, CreatesUniqueDirectories) {
  TempDir first;
  TempDir second;
  EXPECT_NE(first.path(), second.path());
  EXPECT_TRUE(std::filesystem::is_directory(first.path()));
  EXPECT_TRUE(std::filesystem::is_directory(second.path()));
}

}  // namespace
}  // namespace imagenote

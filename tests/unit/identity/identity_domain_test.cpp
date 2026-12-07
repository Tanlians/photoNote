#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "modules/identity/domain/profile.h"
#include "modules/identity/domain/user.h"
#include "modules/identity/domain/user_session.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

TEST(IdentityDomainTest, NormalizesAndValidatesUsername) {
  const auto username = NormalizeUsername("  Alice_01 ");
  ASSERT_TRUE(username.ok());
  EXPECT_EQ(username.value(), "alice_01");

  EXPECT_FALSE(NormalizeUsername("ab").ok());
  EXPECT_FALSE(NormalizeUsername("alice-1").ok());
  EXPECT_FALSE(NormalizeUsername("alice 1").ok());
  EXPECT_FALSE(NormalizeUsername("abcdefghijklmnopqrstuvwxyz1234567").ok());
}

TEST(IdentityDomainTest, ValidatesPasswordLength) {
  EXPECT_TRUE(ValidatePassword("12345678").ok());
  EXPECT_FALSE(ValidatePassword("short").ok());
  EXPECT_FALSE(ValidatePassword(std::string(129, 'a')).ok());
  std::string with_nul = "12345678";
  with_nul.push_back('\0');
  EXPECT_FALSE(ValidatePassword(with_nul).ok());
}

TEST(IdentityDomainTest, NormalizesProfile) {
  const auto profile = MakeProfile("  Alice  ", " hello\nworld ");
  ASSERT_TRUE(profile.ok());
  EXPECT_EQ(profile.value().display_name, "Alice");
  EXPECT_EQ(profile.value().bio, " hello\nworld ");

  EXPECT_FALSE(MakeProfile("   ", "").ok());
  EXPECT_FALSE(MakeProfile(std::string(65, 'a'), "").ok());
  EXPECT_FALSE(MakeProfile("Alice", std::string(501, 'b')).ok());
}

TEST(IdentityDomainTest, SessionActiveOnlyBeforeExpiryAndWithoutRevocation) {
  using Clock = std::chrono::system_clock;
  const Clock::time_point created = Clock::time_point{std::chrono::seconds{100}};
  UserSession session;
  session.created_at = created;
  session.expires_at = created + std::chrono::seconds{10};

  EXPECT_TRUE(session.IsActiveAt(created));
  EXPECT_TRUE(session.IsActiveAt(created + std::chrono::seconds{9}));
  EXPECT_FALSE(session.IsActiveAt(created + std::chrono::seconds{10}));

  session.revoked_at = created + std::chrono::seconds{1};
  EXPECT_FALSE(session.IsActiveAt(created + std::chrono::seconds{2}));
}

}  // namespace
}  // namespace identity
}  // namespace imagenote

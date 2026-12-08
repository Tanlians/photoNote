#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>

#include "modules/identity/application/authenticate_session.h"
#include "modules/identity/application/cleanup_expired_sessions.h"
#include "modules/identity/application/get_current_user.h"
#include "modules/identity/application/get_user.h"
#include "modules/identity/application/login_user.h"
#include "modules/identity/application/logout_user.h"
#include "modules/identity/application/register_user.h"
#include "modules/identity/application/update_profile.h"
#include "modules/identity/domain/user.h"
#include "shared/error.h"
#include "support/fake_clock.h"
#include "support/fake_login_rate_limiter.h"
#include "support/fake_password_hasher.h"
#include "support/fake_session_repository.h"
#include "support/fake_token_generator.h"
#include "support/fake_user_repository.h"

namespace imagenote {
namespace identity {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

TimePoint FixedTime() {
  return TimePoint{std::chrono::milliseconds{1796032800123LL}};
}

RegisterUserRequest RegisterRequest(std::string username = "alice",
                                    std::string password = "secret123",
                                    std::string display_name = "Alice") {
  return RegisterUserRequest{std::move(username), std::move(password), std::move(display_name)};
}

class IdentityApplicationTest : public ::testing::Test {
 protected:
  IdentityApplicationTest()
      : clock_(FixedTime()),
        users_(),
        sessions_(),
        hasher_(),
        tokens_(),
        rate_limiter_(),
        register_(users_, hasher_, clock_),
        login_(users_, sessions_, hasher_, tokens_, clock_, std::chrono::hours{1}, rate_limiter_),
        logout_(sessions_, clock_),
        get_current_(users_),
        get_user_(users_),
        update_(users_, clock_),
        authenticate_(sessions_, tokens_, clock_) {
  }

  UserProfile RegisterAlice() {
    auto profile = register_.Execute(RegisterRequest());
    EXPECT_TRUE(profile.ok()) << profile.error().detail;
    return profile.value();
  }

  LoginUserResult LoginAlice() {
    auto result = login_.Execute("alice", "secret123", "127.0.0.1");
    EXPECT_TRUE(result.ok()) << result.error().detail;
    return result.value();
  }

  FakeClock clock_;
  FakeUserRepository users_;
  FakeSessionRepository sessions_;
  FakePasswordHasher hasher_;
  FakeTokenGenerator tokens_;
  FakeLoginRateLimiter rate_limiter_;
  RegisterUser register_;
  LoginUser login_;
  LogoutUser logout_;
  GetCurrentUser get_current_;
  GetUser get_user_;
  UpdateProfile update_;
  AuthenticateSession authenticate_;
};

TEST_F(IdentityApplicationTest, RegistersNormalizedUserAndHashesPassword) {
  auto profile = register_.Execute(RegisterRequest("  Alice  ", "secret123", "  Alice A  "));
  ASSERT_TRUE(profile.ok()) << profile.error().detail;
  EXPECT_EQ(profile.value().id, 1u);
  EXPECT_EQ(profile.value().username, "alice");
  EXPECT_EQ(profile.value().display_name, "Alice A");

  ASSERT_EQ(users_.Users().size(), 1u);
  EXPECT_EQ(users_.Users()[0].password_hash, "fake:secret123");
  EXPECT_NE(users_.Users()[0].password_hash, "secret123");
}

TEST_F(IdentityApplicationTest, RejectsDuplicateAndInvalidRegistrations) {
  RegisterAlice();
  const auto duplicate = register_.Execute(RegisterRequest("ALICE"));
  ASSERT_FALSE(duplicate.ok());
  EXPECT_EQ(duplicate.error().code, ErrorCode::kConflict);

  const auto bad_name = register_.Execute(RegisterRequest("a"));
  ASSERT_FALSE(bad_name.ok());
  EXPECT_EQ(bad_name.error().code, ErrorCode::kInvalidArgument);

  const auto bad_password = register_.Execute(RegisterRequest("bob", "short"));
  ASSERT_FALSE(bad_password.ok());
  EXPECT_EQ(bad_password.error().code, ErrorCode::kInvalidArgument);
}

TEST_F(IdentityApplicationTest, HashFailureDoesNotCreateUser) {
  hasher_.SetFail(true);
  const auto result = register_.Execute(RegisterRequest());
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kUnavailable);
  EXPECT_TRUE(users_.Users().empty());
}

TEST_F(IdentityApplicationTest, LoginCreatesSessionWithTokenHashAndExpiry) {
  RegisterAlice();
  const LoginUserResult result = LoginAlice();

  EXPECT_EQ(result.token, "token-1");
  EXPECT_EQ(result.user.username, "alice");
  EXPECT_EQ(result.expires_at, clock_.Now() + std::chrono::hours{1});
  ASSERT_EQ(sessions_.Sessions().size(), 1u);
  EXPECT_EQ(sessions_.Sessions()[0].token_hash, "fake-token-hash:token-1");
  EXPECT_NE(sessions_.Sessions()[0].token_hash, result.token);
}

TEST_F(IdentityApplicationTest, LoginRejectsUnknownUserWrongPasswordAndDisabledUser) {
  auto unknown = login_.Execute("alice", "secret123", "127.0.0.1");
  ASSERT_FALSE(unknown.ok());
  EXPECT_EQ(unknown.error().code, ErrorCode::kUnauthenticated);

  RegisterAlice();
  auto wrong = login_.Execute("alice", "wrong-password", "127.0.0.1");
  ASSERT_FALSE(wrong.ok());
  EXPECT_EQ(wrong.error().code, ErrorCode::kUnauthenticated);

  auto user = users_.FindByUsername("alice");
  ASSERT_TRUE(user.ok());
  ASSERT_TRUE(user.value().has_value());
  User disabled = *user.value();
  disabled.status = UserStatus::kDisabled;
  // Fake repository has no update-status API; use a fresh repository below.
  FakeUserRepository disabled_users;
  auto created = disabled_users.Create(disabled);
  ASSERT_TRUE(created.ok());
  LoginUser disabled_login(disabled_users, sessions_, hasher_, tokens_, clock_,
                           std::chrono::hours{1}, rate_limiter_);
  auto result = disabled_login.Execute("alice", "secret123", "127.0.0.1");
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kUnauthenticated);
}

TEST_F(IdentityApplicationTest, LoginRateLimitFailsClosedAndSkipsCredentials) {
  RegisterAlice();
  rate_limiter_.SetAllow(false);
  auto blocked = login_.Execute("alice", "secret123", "127.0.0.1");
  ASSERT_FALSE(blocked.ok());
  EXPECT_EQ(blocked.error().code, ErrorCode::kRateLimited);
  EXPECT_TRUE(sessions_.Sessions().empty());
  EXPECT_EQ(rate_limiter_.attempts(), 1u);
  EXPECT_EQ(rate_limiter_.last_attempt().username, "alice");
  EXPECT_EQ(rate_limiter_.last_attempt().client_ip, "127.0.0.1");

  rate_limiter_.SetAllow(true);
  rate_limiter_.SetFail(true);
  auto unavailable = login_.Execute("alice", "secret123", "127.0.0.1");
  ASSERT_FALSE(unavailable.ok());
  EXPECT_EQ(unavailable.error().code, ErrorCode::kUnavailable);
  EXPECT_TRUE(sessions_.Sessions().empty());
}

TEST_F(IdentityApplicationTest, SuccessfulLoginResetsRateLimit) {
  RegisterAlice();
  const LoginUserResult result = LoginAlice();
  EXPECT_EQ(result.user.username, "alice");
  EXPECT_EQ(rate_limiter_.attempts(), 1u);
  EXPECT_EQ(rate_limiter_.resets(), 1u);
  EXPECT_EQ(rate_limiter_.last_reset().username, "alice");
  EXPECT_EQ(rate_limiter_.last_reset().client_ip, "127.0.0.1");

  // A cache reset failure must not hide a successful authentication.
  rate_limiter_.SetResetFail(true);
  const LoginUserResult second = LoginAlice();
  EXPECT_EQ(second.user.username, "alice");
  EXPECT_EQ(rate_limiter_.resets(), 2u);
}

TEST_F(IdentityApplicationTest, AuthenticateSessionValidatesExpiryAndRevocation) {
  RegisterAlice();
  const LoginUserResult result = LoginAlice();

  auto authenticated = authenticate_.Execute(result.token);
  ASSERT_TRUE(authenticated.ok()) << authenticated.error().detail;
  EXPECT_EQ(authenticated.value().user_id, 1u);
  EXPECT_EQ(authenticated.value().session_id, 1u);

  auto missing = authenticate_.Execute("missing-token");
  ASSERT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kUnauthenticated);

  clock_.SetNow(result.expires_at);
  auto expired = authenticate_.Execute(result.token);
  ASSERT_FALSE(expired.ok());
  EXPECT_EQ(expired.error().code, ErrorCode::kUnauthenticated);
}

TEST_F(IdentityApplicationTest, LogoutRevokesCurrentSession) {
  RegisterAlice();
  const LoginUserResult result = LoginAlice();
  auto authenticated = authenticate_.Execute(result.token);
  ASSERT_TRUE(authenticated.ok());

  const Status revoked = logout_.Execute(authenticated.value().session_id);
  ASSERT_TRUE(revoked.ok());

  auto after = authenticate_.Execute(result.token);
  ASSERT_FALSE(after.ok());
  EXPECT_EQ(after.error().code, ErrorCode::kUnauthenticated);
}

TEST_F(IdentityApplicationTest, CleanupExpiredSessionsDeletesOnlyExpiredRows) {
  RegisterAlice();
  const LoginUserResult result = LoginAlice();

  CleanupExpiredSessions cleanup(sessions_, clock_);
  auto none = cleanup.Execute();
  ASSERT_TRUE(none.ok()) << none.error().detail;
  EXPECT_EQ(none.value(), 0u);
  EXPECT_EQ(sessions_.Sessions().size(), 1u);

  clock_.Advance(std::chrono::hours{2});
  auto removed = cleanup.Execute();
  ASSERT_TRUE(removed.ok()) << removed.error().detail;
  EXPECT_EQ(removed.value(), 1u);
  EXPECT_TRUE(sessions_.Sessions().empty());

  auto rejected = authenticate_.Execute(result.token);
  ASSERT_FALSE(rejected.ok());
  EXPECT_EQ(rejected.error().code, ErrorCode::kUnauthenticated);
}

TEST_F(IdentityApplicationTest, GetsCurrentAndPublicProfile) {
  const UserProfile registered = RegisterAlice();

  auto current = get_current_.Execute(registered.id);
  ASSERT_TRUE(current.ok());
  EXPECT_EQ(current.value().username, "alice");

  auto public_user = get_user_.Execute(registered.id);
  ASSERT_TRUE(public_user.ok());
  EXPECT_EQ(public_user.value().display_name, "Alice");

  auto missing = get_user_.Execute(999);
  ASSERT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kNotFound);
}

TEST_F(IdentityApplicationTest, UpdatesOnlyProvidedProfileFields) {
  const UserProfile registered = RegisterAlice();

  UpdateProfileRequest name_only;
  name_only.display_name = "Alice Chen";
  auto updated = update_.Execute(registered.id, name_only);
  ASSERT_TRUE(updated.ok()) << updated.error().detail;
  EXPECT_EQ(updated.value().display_name, "Alice Chen");
  EXPECT_EQ(updated.value().bio, "");

  UpdateProfileRequest bio_only;
  bio_only.bio = "hello";
  auto updated_again = update_.Execute(registered.id, bio_only);
  ASSERT_TRUE(updated_again.ok());
  EXPECT_EQ(updated_again.value().display_name, "Alice Chen");
  EXPECT_EQ(updated_again.value().bio, "hello");

  UpdateProfileRequest empty;
  auto invalid = update_.Execute(registered.id, empty);
  ASSERT_FALSE(invalid.ok());
  EXPECT_EQ(invalid.error().code, ErrorCode::kInvalidArgument);
}

}  // namespace
}  // namespace identity
}  // namespace imagenote

#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "modules/identity/domain/profile.h"
#include "modules/identity/domain/user.h"
#include "modules/identity/domain/user_session.h"
#include "modules/identity/infrastructure/mysql_session_repository.h"
#include "modules/identity/infrastructure/mysql_user_repository.h"
#include "platform/config/app_config.h"
#include "platform/logging/logger.h"
#include "platform/migration/migration_runner.h"
#include "platform/migration/mysql_migration_store.h"
#include "platform/mysql/mysql_client.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"

#ifndef IMAGENOTE_MIGRATIONS_DIR
#error "IMAGENOTE_MIGRATIONS_DIR must be defined"
#endif

namespace imagenote {
namespace identity {
namespace {

class NoopLogger final : public ILogger {
 public:
  bool Enabled(LogLevel) const override {
    return false;
  }
  void Log(LogLevel, std::string_view, std::initializer_list<LogField>) override {
  }
};

struct MySqlTestEnv {
  std::string host;
  uint16_t port = 0;
  std::string database;
  std::string user;
  std::string password;
};

bool LoadEnv(MySqlTestEnv* env) {
  const char* host = std::getenv("IMAGENOTE_TEST_MYSQL_HOST");
  const char* port = std::getenv("IMAGENOTE_TEST_MYSQL_PORT");
  const char* database = std::getenv("IMAGENOTE_TEST_MYSQL_DATABASE");
  const char* user = std::getenv("IMAGENOTE_TEST_MYSQL_USER");
  const char* password = std::getenv("IMAGENOTE_TEST_MYSQL_PASSWORD");
  if (host == nullptr || port == nullptr || database == nullptr || user == nullptr ||
      password == nullptr) {
    return false;
  }
  env->host = host;
  env->port = static_cast<uint16_t>(std::atoi(port));
  env->database = database;
  env->user = user;
  env->password = password;
  return true;
}

MySqlConfig ConfigFor(const MySqlTestEnv& env) {
  MySqlConfig config;
  config.host = env.host;
  config.port = env.port;
  config.database = env.database;
  config.user = env.user;
  config.password = env.password;
  config.connection_type = "pooled";
  config.timeout_ms = 2000;
  config.connect_timeout_ms = 2000;
  config.charset = "utf8mb4_general_ci";
  return config;
}

std::string UniqueKey(const char* prefix) {
  static std::atomic<unsigned long long> counter{0};
  return std::string(prefix) + std::to_string(::getpid()) + "_" + std::to_string(counter++);
}

std::string PaddedTokenHash() {
  std::string hash = UniqueKey("th_");
  hash.resize(64, 'a');
  return hash;
}

class IdentityRepositoryIntegrationTest : public ::testing::Test {
 protected:
  void SetUp() override {
    if (!LoadEnv(&env_)) {
      GTEST_SKIP() << "Set IMAGENOTE_TEST_MYSQL_* (source .deps/mysql-data/test.env)";
    }
    auto created = MySqlClient::Create(ConfigFor(env_), logger_);
    ASSERT_TRUE(created.ok()) << created.error().detail;
    client_ = std::move(created).value();
    ASSERT_TRUE(client_->Ping().ok());

    MySqlMigrationStore store(*client_);
    MigrationRunner runner(store, logger_);
    const Status migration = runner.Up(std::filesystem::path(IMAGENOTE_MIGRATIONS_DIR));
    ASSERT_TRUE(migration.ok()) << migration.error().detail;
    username_ = UniqueKey("it_");
  }

  void TearDown() override {
    if (client_ && !username_.empty()) {
      client_->Execute("DELETE FROM users WHERE username = ?", {username_});
    }
  }

  User NewUser() {
    auto profile = MakeProfile("Integration User", "bio");
    EXPECT_TRUE(profile.ok());
    User user;
    user.username = username_;
    user.password_hash = "test-hash";
    user.profile = std::move(profile).value();
    user.status = UserStatus::kActive;
    user.created_at = std::chrono::system_clock::now();
    user.updated_at = user.created_at;
    return user;
  }

  MySqlTestEnv env_;
  NoopLogger logger_;
  std::unique_ptr<MySqlClient> client_;
  std::string username_;
};

TEST_F(IdentityRepositoryIntegrationTest, UserCrudAndDuplicateConflict) {
  MySqlUserRepository users(*client_);
  User user = NewUser();

  auto id = users.Create(user);
  ASSERT_TRUE(id.ok()) << id.error().detail;
  EXPECT_NE(id.value(), 0u);

  auto by_name = users.FindByUsername(username_);
  ASSERT_TRUE(by_name.ok()) << by_name.error().detail;
  ASSERT_TRUE(by_name.value().has_value());
  EXPECT_EQ(by_name.value()->id, id.value());
  EXPECT_EQ(by_name.value()->profile.display_name, "Integration User");

  auto by_id = users.FindById(id.value());
  ASSERT_TRUE(by_id.ok());
  ASSERT_TRUE(by_id.value().has_value());

  auto duplicate = users.Create(NewUser());
  ASSERT_FALSE(duplicate.ok());
  EXPECT_EQ(duplicate.error().code, ErrorCode::kConflict);

  auto profile = MakeProfile("Updated User", "new bio");
  ASSERT_TRUE(profile.ok());
  const Status updated =
      users.UpdateProfile(id.value(), profile.value(), std::chrono::system_clock::now());
  ASSERT_TRUE(updated.ok()) << updated.error().detail;
  auto reloaded = users.FindById(id.value());
  ASSERT_TRUE(reloaded.ok());
  ASSERT_TRUE(reloaded.value().has_value());
  EXPECT_EQ(reloaded.value()->profile.display_name, "Updated User");
  EXPECT_EQ(reloaded.value()->profile.bio, "new bio");
}

TEST_F(IdentityRepositoryIntegrationTest, SessionCreateFindRevokeAndExpiry) {
  MySqlUserRepository users(*client_);
  MySqlSessionRepository sessions(*client_);
  auto user_id = users.Create(NewUser());
  ASSERT_TRUE(user_id.ok()) << user_id.error().detail;

  const auto now = std::chrono::system_clock::now();
  UserSession session;
  session.user_id = user_id.value();
  session.token_hash = PaddedTokenHash();
  session.created_at = now;
  session.expires_at = now + std::chrono::hours{1};

  auto session_id = sessions.Create(session);
  ASSERT_TRUE(session_id.ok()) << session_id.error().detail;

  auto found = sessions.FindByTokenHash(session.token_hash);
  ASSERT_TRUE(found.ok()) << found.error().detail;
  ASSERT_TRUE(found.value().has_value());
  EXPECT_EQ(found.value()->id, session_id.value());
  EXPECT_FALSE(found.value()->revoked_at.has_value());

  const Status revoked = sessions.Revoke(session_id.value(), now + std::chrono::minutes{1});
  ASSERT_TRUE(revoked.ok()) << revoked.error().detail;
  auto after = sessions.FindByTokenHash(session.token_hash);
  ASSERT_TRUE(after.ok());
  ASSERT_TRUE(after.value().has_value());
  EXPECT_TRUE(after.value()->revoked_at.has_value());

  UserSession expired;
  expired.user_id = user_id.value();
  expired.token_hash = PaddedTokenHash();
  expired.created_at = now - std::chrono::hours{2};
  expired.expires_at = now - std::chrono::hours{1};
  auto expired_id = sessions.Create(expired);
  ASSERT_TRUE(expired_id.ok()) << expired_id.error().detail;
  const auto cleaned = sessions.DeleteExpired(now);
  ASSERT_TRUE(cleaned.ok()) << cleaned.error().detail;
  EXPECT_GE(cleaned.value(), 1u);
  auto gone = sessions.FindByTokenHash(expired.token_hash);
  ASSERT_TRUE(gone.ok());
  EXPECT_FALSE(gone.value().has_value());
}

}  // namespace
}  // namespace identity
}  // namespace imagenote

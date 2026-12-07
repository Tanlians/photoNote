#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include "modules/media/domain/media_object.h"
#include "modules/media/infrastructure/mysql_media_repository.h"
#include "platform/config/app_config.h"
#include "platform/logging/logger.h"
#include "platform/migration/migration_runner.h"
#include "platform/migration/mysql_migration_store.h"
#include "platform/mysql/mysql_client.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"
#include "shared/types/object_key.h"
#include "support/fake_random.h"

#ifndef IMAGENOTE_MIGRATIONS_DIR
#error "IMAGENOTE_MIGRATIONS_DIR must be defined"
#endif

namespace imagenote {
namespace media {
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

std::string UniqueUsername() {
  static std::atomic<unsigned long long> counter{0};
  return "media_" + std::to_string(::getpid()) + "_" + std::to_string(counter++);
}

class MediaRepositoryIntegrationTest : public ::testing::Test {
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

    username_ = UniqueUsername();
    auto user = client_->Execute(
        "INSERT INTO users (username, password_hash, display_name, bio, status, created_at, "
        "updated_at) VALUES (?, ?, ?, ?, 1, ?, ?)",
        {username_, std::string("test-hash"), std::string("Media Owner"), std::string(""),
         std::string("2026-01-01 00:00:00"), std::string("2026-01-01 00:00:00")});
    ASSERT_TRUE(user.ok()) << user.error().detail;
    owner_id_ = user.value().last_insert_id;
    ASSERT_NE(owner_id_, 0u);
  }

  void TearDown() override {
    if (client_ && !username_.empty()) {
      client_->Execute("DELETE FROM users WHERE username = ?", {username_});
    }
  }

  MediaObject NewObject() {
    FakeRandom random(11);
    auto key = ObjectKey::Generate(random);
    EXPECT_TRUE(key.ok());
    const auto now = std::chrono::system_clock::now();
    MediaObject object;
    object.owner_user_id = owner_id_;
    object.object_key = key.value();
    object.mime_type = "image/png";
    object.original_filename = "photo.png";
    object.size_bytes = 123;
    object.status = MediaStatus::kActive;
    object.created_at = now;
    object.updated_at = now;
    return object;
  }

  MySqlTestEnv env_;
  NoopLogger logger_;
  std::unique_ptr<MySqlClient> client_;
  std::string username_;
  std::uint64_t owner_id_ = 0;
};

TEST_F(MediaRepositoryIntegrationTest, CreateFindMarkDeletingAndDelete) {
  MySqlMediaRepository repository(*client_);
  auto id = repository.Create(NewObject());
  ASSERT_TRUE(id.ok()) << id.error().detail;
  EXPECT_NE(id.value(), 0u);

  auto found = repository.FindById(id.value());
  ASSERT_TRUE(found.ok()) << found.error().detail;
  ASSERT_TRUE(found.value().has_value());
  EXPECT_EQ(found.value()->owner_user_id, owner_id_);
  EXPECT_EQ(found.value()->mime_type, "image/png");
  ASSERT_TRUE(found.value()->object_key.has_value());

  const auto updated = std::chrono::system_clock::now();
  ASSERT_TRUE(repository.MarkDeleting(id.value(), updated).ok());
  auto deleting = repository.FindById(id.value());
  ASSERT_TRUE(deleting.ok());
  ASSERT_TRUE(deleting.value().has_value());
  EXPECT_EQ(deleting.value()->status, MediaStatus::kDeleting);

  ASSERT_TRUE(repository.Delete(id.value()).ok());
  auto missing = repository.FindById(id.value());
  ASSERT_TRUE(missing.ok());
  EXPECT_FALSE(missing.value().has_value());
}

}  // namespace
}  // namespace media
}  // namespace imagenote

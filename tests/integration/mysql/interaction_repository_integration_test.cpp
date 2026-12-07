#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include "modules/interaction/domain/comment.h"
#include "modules/interaction/infrastructure/mysql_comment_repository.h"
#include "modules/interaction/infrastructure/mysql_like_repository.h"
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
namespace interaction {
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
  return "int_" + std::to_string(::getpid()) + "_" + std::to_string(counter++);
}

class InteractionRepositoryIntegrationTest : public ::testing::Test {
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
        {username_, std::string("test-hash"), std::string("Interaction Owner"), std::string(""),
         std::string("2026-01-01 00:00:00"), std::string("2026-01-01 00:00:00")});
    ASSERT_TRUE(user.ok()) << user.error().detail;
    user_id_ = user.value().last_insert_id;
    ASSERT_NE(user_id_, 0u);

    auto note = client_->Execute(
        "INSERT INTO notes (author_user_id, title, content, created_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?)",
        {user_id_, std::string("Interaction note"), std::string("content"),
         std::string("2026-01-01 00:00:00"), std::string("2026-01-01 00:00:00")});
    ASSERT_TRUE(note.ok()) << note.error().detail;
    note_id_ = note.value().last_insert_id;
    ASSERT_NE(note_id_, 0u);
  }

  void TearDown() override {
    if (client_ && !username_.empty()) {
      client_->Execute("DELETE FROM users WHERE username = ?", {username_});
    }
  }

  MySqlTestEnv env_;
  NoopLogger logger_;
  std::unique_ptr<MySqlClient> client_;
  std::string username_;
  std::uint64_t user_id_ = 0;
  std::uint64_t note_id_ = 0;
};

TEST_F(InteractionRepositoryIntegrationTest, CommentsAndLikesWithCascade) {
  MySqlCommentRepository comments(*client_);
  MySqlLikeRepository likes(*client_);
  const auto now = std::chrono::system_clock::now();

  Comment comment;
  comment.note_id = note_id_;
  comment.author_user_id = user_id_;
  comment.content = "hello";
  comment.created_at = now;
  auto comment_id = comments.Create(comment);
  ASSERT_TRUE(comment_id.ok()) << comment_id.error().detail;

  auto listed = comments.ListByNote(note_id_, 50);
  ASSERT_TRUE(listed.ok()) << listed.error().detail;
  ASSERT_EQ(listed.value().size(), 1u);
  EXPECT_EQ(listed.value()[0].content, "hello");

  auto comment_count = comments.Count(note_id_);
  ASSERT_TRUE(comment_count.ok());
  EXPECT_EQ(comment_count.value(), 1u);

  auto found = comments.FindById(comment_id.value());
  ASSERT_TRUE(found.ok());
  ASSERT_TRUE(found.value().has_value());
  EXPECT_EQ(found.value()->author_user_id, user_id_);

  ASSERT_TRUE(likes.Add(user_id_, note_id_, now).ok());
  ASSERT_TRUE(likes.Add(user_id_, note_id_, now).ok());  // idempotent
  auto liked = likes.IsLiked(user_id_, note_id_);
  ASSERT_TRUE(liked.ok());
  EXPECT_FALSE(liked.value());
  auto count = likes.Count(note_id_);
  ASSERT_TRUE(count.ok());
  EXPECT_EQ(count.value(), 1u);
  ASSERT_TRUE(likes.Remove(user_id_, note_id_).ok());
  ASSERT_TRUE(likes.Remove(user_id_, note_id_).ok());
  count = likes.Count(note_id_);
  ASSERT_TRUE(count.ok());
  EXPECT_EQ(count.value(), 0u);

  ASSERT_TRUE(comments.Delete(comment_id.value()).ok());
  auto gone = comments.FindById(comment_id.value());
  ASSERT_TRUE(gone.ok());
  EXPECT_FALSE(gone.value().has_value());

  // Recreate interaction rows, then delete the note and verify cascade.
  comment_id = comments.Create(comment);
  ASSERT_TRUE(comment_id.ok());
  ASSERT_TRUE(likes.Add(user_id_, note_id_, now).ok());
  ASSERT_TRUE(client_->Execute("DELETE FROM notes WHERE id = ?", {MySqlParam(note_id_)}).ok());

  auto after_note = comments.FindById(comment_id.value());
  ASSERT_TRUE(after_note.ok());
  EXPECT_FALSE(after_note.value().has_value());
  auto after_count = likes.Count(note_id_);
  ASSERT_TRUE(after_count.ok());
  EXPECT_EQ(after_count.value(), 0u);
}

}  // namespace
}  // namespace interaction
}  // namespace imagenote

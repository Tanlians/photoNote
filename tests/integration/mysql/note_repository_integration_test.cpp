#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "modules/media/domain/media_object.h"
#include "modules/media/infrastructure/mysql_media_repository.h"
#include "modules/note/domain/note.h"
#include "modules/note/infrastructure/mysql_note_media_reference_checker.h"
#include "modules/note/infrastructure/mysql_note_repository.h"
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
namespace note {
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
  return "note_" + std::to_string(::getpid()) + "_" + std::to_string(counter++);
}

std::uint64_t UniqueSeed() {
  static std::atomic<std::uint64_t> counter{0};
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  return (static_cast<std::uint64_t>(::getpid()) << 32) ^ static_cast<std::uint64_t>(now) ^
         counter.fetch_add(1);
}

class NoteRepositoryIntegrationTest : public ::testing::Test {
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
        {username_, std::string("test-hash"), std::string("Note Owner"), std::string(""),
         std::string("2026-01-01 00:00:00"), std::string("2026-01-01 00:00:00")});
    ASSERT_TRUE(user.ok()) << user.error().detail;
    owner_id_ = user.value().last_insert_id;
    ASSERT_NE(owner_id_, 0u);

    FakeRandom random(UniqueSeed());
    auto key = ObjectKey::Generate(random);
    ASSERT_TRUE(key.ok());
    media_ = std::make_unique<media::MySqlMediaRepository>(*client_);
    media::MediaObject media_object;
    media_object.owner_user_id = owner_id_;
    media_object.object_key = key.value();
    media_object.mime_type = "image/png";
    media_object.original_filename = "photo.png";
    media_object.size_bytes = 10;
    media_object.status = media::MediaStatus::kActive;
    media_object.created_at = std::chrono::system_clock::now();
    media_object.updated_at = media_object.created_at;
    auto media_id = media_->Create(media_object);
    ASSERT_TRUE(media_id.ok()) << media_id.error().detail;
    media_id_ = media_id.value();
  }

  void TearDown() override {
    if (client_ && !username_.empty()) {
      client_->Execute("DELETE FROM users WHERE username = ?", {username_});
    }
  }

  Note NewNote(std::string title, std::chrono::system_clock::time_point created) {
    Note note;
    note.author_user_id = owner_id_;
    note.title = std::move(title);
    note.content = "content";
    note.created_at = created;
    note.updated_at = created;
    return note;
  }

  MySqlTestEnv env_;
  NoopLogger logger_;
  std::unique_ptr<MySqlClient> client_;
  std::string username_;
  std::uint64_t owner_id_ = 0;
  std::unique_ptr<media::MySqlMediaRepository> media_;
  std::uint64_t media_id_ = 0;
};

TEST_F(NoteRepositoryIntegrationTest, CreatesFindsUpdatesAndListsWithCursor) {
  MySqlNoteRepository repository(*client_);
  // Keep this test's notes newer than unrelated rows left by smoke tests so
  // the global latest-page assertion remains deterministic.
  const auto base = std::chrono::system_clock::now() + std::chrono::hours{24};

  auto first_id = repository.Create(NewNote("First", base), {media_id_});
  ASSERT_TRUE(first_id.ok()) << first_id.error().detail;
  auto second_id = repository.Create(NewNote("Second", base + std::chrono::seconds{1}), {});
  ASSERT_TRUE(second_id.ok()) << second_id.error().detail;

  auto found = repository.FindById(first_id.value());
  ASSERT_TRUE(found.ok()) << found.error().detail;
  ASSERT_TRUE(found.value().has_value());
  EXPECT_EQ(found.value()->note.title, "First");
  ASSERT_EQ(found.value()->media_ids.size(), 1u);
  EXPECT_EQ(found.value()->media_ids[0], media_id_);

  auto page1 = repository.ListLatest(std::nullopt, 1);
  ASSERT_TRUE(page1.ok()) << page1.error().detail;
  ASSERT_EQ(page1.value().notes.size(), 1u);
  EXPECT_TRUE(page1.value().has_more);
  EXPECT_EQ(page1.value().notes[0].note.title, "Second");
  NoteCursor cursor;
  cursor.created_at = page1.value().notes[0].note.created_at;
  cursor.id = page1.value().notes[0].note.id;
  auto page2 = repository.ListLatest(cursor, 5);
  ASSERT_TRUE(page2.ok());
  ASSERT_FALSE(page2.value().notes.empty());
  EXPECT_EQ(page2.value().notes[0].note.title, "First");

  auto user_page = repository.ListByUser(owner_id_, std::nullopt, 5);
  ASSERT_TRUE(user_page.ok());
  ASSERT_EQ(user_page.value().notes.size(), 2u);

  Note updated = found.value()->note;
  updated.title = "Updated";
  updated.content = "new content";
  ASSERT_TRUE(repository.Update(updated, {}, base + std::chrono::seconds{2}).ok());
  auto reloaded = repository.FindById(first_id.value());
  ASSERT_TRUE(reloaded.ok());
  ASSERT_TRUE(reloaded.value().has_value());
  EXPECT_EQ(reloaded.value()->note.title, "Updated");
  EXPECT_TRUE(reloaded.value()->media_ids.empty());

  MySqlNoteMediaReferenceChecker checker(*client_);
  // The reference was removed by the update, so media is deletable again.
  auto referenced = checker.IsReferenced(media_id_);
  ASSERT_TRUE(referenced.ok());
  EXPECT_FALSE(referenced.value());
}

TEST_F(NoteRepositoryIntegrationTest, RanksByLikesAndViews) {
  MySqlNoteRepository repository(*client_);
  const auto now = std::chrono::system_clock::now();
  auto first_id = repository.Create(NewNote("Ranked first", now), {});
  ASSERT_TRUE(first_id.ok()) << first_id.error().detail;
  auto second_id = repository.Create(NewNote("Ranked second", now), {});
  ASSERT_TRUE(second_id.ok()) << second_id.error().detail;

  auto like =
      client_->Execute("INSERT INTO note_likes (user_id, note_id, created_at) VALUES (?, ?, ?)",
                       {owner_id_, second_id.value(), std::string("2026-01-01 00:00:00")});
  ASSERT_TRUE(like.ok()) << like.error().detail;
  auto comment = client_->Execute(
      "INSERT INTO comments (note_id, author_user_id, content, created_at) "
      "VALUES (?, ?, 'ranked comment', ?)",
      {second_id.value(), owner_id_, std::string("2026-01-01 00:00:00")});
  ASSERT_TRUE(comment.ok()) << comment.error().detail;
  ASSERT_TRUE(repository.IncrementViewCount(first_id.value()).ok());
  ASSERT_TRUE(repository.IncrementViewCount(first_id.value()).ok());

  auto by_likes = repository.ListRanked(RankingSort::kLikes, std::nullopt, 50);
  ASSERT_TRUE(by_likes.ok()) << by_likes.error().detail;
  bool found_second = false;
  bool found_first = false;
  for (const RankedNote& item : by_likes.value().notes) {
    if (item.note.note.id == second_id.value()) {
      found_second = true;
      EXPECT_EQ(item.like_count, 1u);
      EXPECT_EQ(item.comment_count, 1u);
    }
    if (item.note.note.id == first_id.value()) {
      found_first = true;
    }
  }
  EXPECT_TRUE(found_second);
  EXPECT_TRUE(found_first);

  auto by_views = repository.ListRanked(RankingSort::kViews, std::nullopt, 50);
  ASSERT_TRUE(by_views.ok()) << by_views.error().detail;
  for (const RankedNote& item : by_views.value().notes) {
    if (item.note.note.id == first_id.value()) {
      EXPECT_GE(item.note.note.view_count, 2u);
    }
  }

  auto page1 = repository.ListRanked(RankingSort::kLikes, std::nullopt, 1);
  ASSERT_TRUE(page1.ok()) << page1.error().detail;
  ASSERT_EQ(page1.value().notes.size(), 1u);
  ASSERT_TRUE(page1.value().has_more);
  const RankedNote& last = page1.value().notes.back();
  RankingCursor cursor;
  cursor.sort = RankingSort::kLikes;
  cursor.score = last.like_count;
  cursor.created_at = last.note.note.created_at;
  cursor.id = last.note.note.id;
  auto page2 = repository.ListRanked(RankingSort::kLikes, cursor, 1);
  ASSERT_TRUE(page2.ok()) << page2.error().detail;
  ASSERT_EQ(page2.value().notes.size(), 1u);
  EXPECT_NE(page2.value().notes[0].note.note.id, last.note.note.id);
}

TEST_F(NoteRepositoryIntegrationTest, ReferenceCheckerAndNoteDeletion) {
  MySqlNoteRepository repository(*client_);
  const auto now = std::chrono::system_clock::now();
  auto note_id = repository.Create(NewNote("With media", now), {media_id_});
  ASSERT_TRUE(note_id.ok()) << note_id.error().detail;

  MySqlNoteMediaReferenceChecker checker(*client_);
  auto referenced = checker.IsReferenced(media_id_);
  ASSERT_TRUE(referenced.ok());
  EXPECT_TRUE(referenced.value());

  ASSERT_TRUE(repository.Delete(note_id.value()).ok());
  auto after = checker.IsReferenced(media_id_);
  ASSERT_TRUE(after.ok());
  EXPECT_FALSE(after.value());
  auto missing = repository.FindById(note_id.value());
  ASSERT_TRUE(missing.ok());
  EXPECT_FALSE(missing.value().has_value());
}

}  // namespace
}  // namespace note
}  // namespace imagenote

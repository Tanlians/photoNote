#include "platform/storage/local_file_storage.h"

#include <gtest/gtest.h>
#include <sys/stat.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "platform/storage/posix_file_system.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"
#include "shared/types/object_key.h"
#include "support/fake_file_system.h"
#include "support/fake_random.h"
#include "support/sync_wait.h"
#include "support/temp_dir.h"

namespace imagenote {
namespace {

class NoopLogger final : public ILogger {
 public:
  bool Enabled(LogLevel) const override {
    return false;
  }
  void Log(LogLevel, std::string_view, std::initializer_list<LogField>) override {
  }
};

StorageConfig Config(const std::filesystem::path& root, std::size_t workers = 2,
                     std::size_t queue = 64) {
  StorageConfig config;
  config.root = root;
  config.public_base_url = "https://cdn.example.test/uploads";
  config.max_object_bytes = 1024;
  config.worker_threads = workers;
  config.queue_capacity = queue;
  return config;
}

ObjectKey NewKey(FakeRandom& random) {
  auto key = ObjectKey::Generate(random);
  EXPECT_TRUE(key.ok());
  return std::move(key).value();
}

Result<StoredObject> PutSync(LocalFileStorage& storage, const ObjectKey& key, std::string bytes) {
  SyncWait<StoredObject> wait;
  storage.Put(key, std::move(bytes), wait.Callback());
  return wait.Get();
}

Result<ObjectStat> StatSync(LocalFileStorage& storage, const ObjectKey& key) {
  SyncWait<ObjectStat> wait;
  storage.Stat(key, wait.Callback());
  return wait.Get();
}

Status DeleteSync(LocalFileStorage& storage, const ObjectKey& key) {
  StatusWait wait;
  storage.Delete(key, wait.Callback());
  return wait.Get();
}

class LocalFileStorageTest : public ::testing::Test {
 protected:
  LocalFileStorageTest()
      : root_(dir_.File("uploads")),
        config_(Config(root_)),
        storage_(LocalFileStorage::Create(config_, fs_, random_, logger_)) {
  }

  void SetUp() override {
    ASSERT_TRUE(storage_.ok()) << storage_.error().detail;
  }

  TempDir dir_;
  std::filesystem::path root_;
  StorageConfig config_;
  FakeFileSystem fs_;
  FakeRandom random_;
  NoopLogger logger_;
  Result<std::unique_ptr<LocalFileStorage>> storage_;
};

TEST_F(LocalFileStorageTest, PutStatDeleteRoundTrip) {
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, "hello");
  ASSERT_TRUE(put.ok()) << put.error().detail;
  EXPECT_EQ(put.value().size, 5u);
  EXPECT_EQ(put.value().url, "https://cdn.example.test/uploads/" + key.value());

  const auto stat = StatSync(*storage_.value(), key);
  ASSERT_TRUE(stat.ok()) << stat.error().detail;
  EXPECT_EQ(stat.value().size, 5u);

  EXPECT_TRUE(DeleteSync(*storage_.value(), key).ok());
  EXPECT_TRUE(DeleteSync(*storage_.value(), key).ok());
  const auto missing = StatSync(*storage_.value(), key);
  EXPECT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kNotFound);
}

TEST_F(LocalFileStorageTest, RejectsOversizedObjectBeforeEnqueue) {
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, std::string(1025, 'x'));
  EXPECT_FALSE(put.ok());
  EXPECT_EQ(put.error().code, ErrorCode::kInvalidArgument);
  EXPECT_FALSE(std::filesystem::exists(root_ / key.value()));
}

TEST_F(LocalFileStorageTest, ExistingKeyReturnsConflict) {
  const ObjectKey key = NewKey(random_);
  ASSERT_TRUE(PutSync(*storage_.value(), key, "first").ok());
  const auto second = PutSync(*storage_.value(), key, "second");
  EXPECT_FALSE(second.ok());
  EXPECT_EQ(second.error().code, ErrorCode::kConflict);
}

TEST_F(LocalFileStorageTest, CleansTemporaryFileOnWriteFailure) {
  fs_.fail_write = true;
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, "hello");
  EXPECT_FALSE(put.ok());
  EXPECT_FALSE(std::filesystem::exists(root_ / key.value()));
  EXPECT_TRUE(std::filesystem::is_empty(root_ / ".tmp"));
}

TEST_F(LocalFileStorageTest, CleansTemporaryFileOnFsyncFailure) {
  fs_.fail_fsync = true;
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, "hello");
  EXPECT_FALSE(put.ok());
  EXPECT_FALSE(std::filesystem::exists(root_ / key.value()));
  EXPECT_TRUE(std::filesystem::is_empty(root_ / ".tmp"));
}

TEST_F(LocalFileStorageTest, CleansTemporaryFileOnRenameFailure) {
  fs_.fail_rename = true;
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, "hello");
  EXPECT_FALSE(put.ok());
  EXPECT_FALSE(std::filesystem::exists(root_ / key.value()));
  EXPECT_TRUE(std::filesystem::is_empty(root_ / ".tmp"));
}

TEST_F(LocalFileStorageTest, RemovesFinalFileOnDirectoryFsyncFailure) {
  fs_.fail_dir_fsync = true;
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, "hello");
  EXPECT_FALSE(put.ok());
  EXPECT_FALSE(std::filesystem::exists(root_ / key.value()));
}

TEST_F(LocalFileStorageTest, RejectsPutAfterShutdown) {
  storage_.value()->Shutdown();
  const ObjectKey key = NewKey(random_);
  const auto put = PutSync(*storage_.value(), key, "hello");
  EXPECT_FALSE(put.ok());
  EXPECT_EQ(put.error().code, ErrorCode::kUnavailable);
}

TEST(LocalFileStoragePosixTest, CreatesNginxReadableFilesAndDirectories) {
  const mode_t previous_umask = umask(0022);
  TempDir dir;
  PosixFileSystem fs;
  FakeRandom random;
  NoopLogger logger;
  auto created = LocalFileStorage::Create(Config(dir.File("public")), fs, random, logger);
  ASSERT_TRUE(created.ok()) << created.error().detail;
  auto storage = std::move(created).value();

  const ObjectKey key = NewKey(random);
  ASSERT_TRUE(PutSync(*storage, key, "public-image").ok());
  const auto path = dir.File("public") / key.value();
  const auto permissions = std::filesystem::status(path).permissions();
  EXPECT_NE(permissions & std::filesystem::perms::others_read, std::filesystem::perms::none);
  EXPECT_EQ(permissions & std::filesystem::perms::others_write, std::filesystem::perms::none);
  umask(previous_umask);
}

TEST_F(LocalFileStorageTest, BoundedQueueRejectsWhenFull) {
  const std::filesystem::path root = dir_.File("bounded");
  FakeFileSystem blocking_fs;
  FakeRandom random;
  NoopLogger logger;
  auto created = LocalFileStorage::Create(Config(root, 1, 1), blocking_fs, random, logger);
  ASSERT_TRUE(created.ok()) << created.error().detail;
  auto storage = std::move(created).value();

  blocking_fs.BlockWrites();
  const ObjectKey first_key = NewKey(random);
  const ObjectKey second_key = NewKey(random);
  const ObjectKey third_key = NewKey(random);

  SyncWait<StoredObject> first_wait;
  storage->Put(first_key, "first", first_wait.Callback());
  ASSERT_TRUE(blocking_fs.WaitUntilWriteBlocked(std::chrono::milliseconds(2000)));

  SyncWait<StoredObject> second_wait;
  storage->Put(second_key, "second", second_wait.Callback());

  const auto third = PutSync(*storage, third_key, "third");
  EXPECT_FALSE(third.ok());
  EXPECT_EQ(third.error().code, ErrorCode::kResourceExhausted);

  blocking_fs.ReleaseWrites();
  EXPECT_TRUE(first_wait.Get().ok());
  EXPECT_TRUE(second_wait.Get().ok());
}

TEST_F(LocalFileStorageTest, ConcurrentPutsProduceNoTemporaryFiles) {
  constexpr int kThreads = 4;
  constexpr int kPerThread = 10;
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int thread_index = 0; thread_index < kThreads; ++thread_index) {
    threads.emplace_back([&, thread_index]() {
      FakeRandom thread_random(static_cast<uint64_t>(thread_index + 1) * 1000000);
      for (int item = 0; item < kPerThread; ++item) {
        const ObjectKey key = NewKey(thread_random);
        const auto put = PutSync(*storage_.value(), key,
                                 "v" + std::to_string(thread_index) + "_" + std::to_string(item));
        if (!put.ok()) {
          ++failures;
        }
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }
  EXPECT_EQ(failures.load(), 0);
  EXPECT_TRUE(std::filesystem::is_empty(root_ / ".tmp"));
}

}  // namespace
}  // namespace imagenote

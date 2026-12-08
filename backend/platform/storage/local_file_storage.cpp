#include "platform/storage/local_file_storage.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace {

Error StorageError(ErrorCode code, std::string message, std::string detail) {
  return Error{code, std::move(message), std::move(detail), ""};
}

std::string HexEncode(std::string_view bytes) {
  static constexpr char kDigits[] = "0123456789abcdef";
  std::string encoded;
  encoded.reserve(bytes.size() * 2);
  for (const char raw_byte : bytes) {
    const auto byte = static_cast<unsigned char>(raw_byte);
    encoded.push_back(kDigits[byte >> 4]);
    encoded.push_back(kDigits[byte & 0x0f]);
  }
  return encoded;
}

std::string TrimTrailingSlashes(std::string base) {
  while (!base.empty() && base.back() == '/') {
    base.pop_back();
  }
  return base;
}

}  // namespace

LocalFileStorage::LocalFileStorage(StorageConfig config, IFileSystem& fs, IRandom& random,
                                   ILogger& logger, std::filesystem::path root,
                                   std::filesystem::path tmp_dir,
                                   std::unique_ptr<TaskExecutor> executor)
    : config_(std::move(config)),
      fs_(fs),
      random_(random),
      logger_(logger),
      root_(std::move(root)),
      tmp_dir_(std::move(tmp_dir)),
      public_base_(TrimTrailingSlashes(config_.public_base_url)),
      executor_(std::move(executor)) {
}

LocalFileStorage::~LocalFileStorage() {
  Shutdown();
}

Result<std::unique_ptr<LocalFileStorage>> LocalFileStorage::Create(const StorageConfig& config,
                                                                   IFileSystem& fs, IRandom& random,
                                                                   ILogger& logger) {
  if (config.worker_threads == 0 || config.queue_capacity == 0) {
    return Result<std::unique_ptr<LocalFileStorage>>::Err(
        StorageError(ErrorCode::kInvalidArgument, "invalid storage configuration",
                     "worker threads and queue capacity must be positive"));
  }

  // Public image objects are served by Nginx as a separate user. Keep write
  // permission owner-only while allowing other users to traverse/read.
  const Status root_created = fs.CreateDirectories(config.root, 0755);
  if (!root_created.ok()) {
    return Result<std::unique_ptr<LocalFileStorage>>::Err(root_created.error());
  }
  auto root = fs.Canonicalize(config.root);
  if (!root.ok()) {
    return Result<std::unique_ptr<LocalFileStorage>>::Err(root.error());
  }
  const std::filesystem::path tmp_dir = root.value() / ".tmp";
  const Status tmp_created = fs.CreateDirectories(tmp_dir, 0700);
  if (!tmp_created.ok()) {
    return Result<std::unique_ptr<LocalFileStorage>>::Err(tmp_created.error());
  }

  std::unique_ptr<TaskExecutor> executor;
  try {
    executor = std::make_unique<TaskExecutor>(config.worker_threads, config.queue_capacity);
  } catch (const std::invalid_argument& error) {
    return Result<std::unique_ptr<LocalFileStorage>>::Err(
        StorageError(ErrorCode::kInvalidArgument, "invalid storage configuration", error.what()));
  }

  return Result<std::unique_ptr<LocalFileStorage>>::Ok(
      std::unique_ptr<LocalFileStorage>(new LocalFileStorage(
          config, fs, random, logger, root.value(), tmp_dir, std::move(executor))));
}

void LocalFileStorage::Shutdown() {
  const bool already_stopped = stopped_.exchange(true);
  if (already_stopped) {
    return;
  }
  if (executor_) {
    executor_->Shutdown();
  }
}

void LocalFileStorage::Put(ObjectKey key, std::string bytes, PutCallback done) {
  if (bytes.size() > config_.max_object_bytes) {
    done(Result<StoredObject>::Err(StorageError(ErrorCode::kInvalidArgument, "object too large",
                                                "object exceeds configured limit")));
    return;
  }
  if (stopped_.load() || !executor_) {
    done(Result<StoredObject>::Err(
        StorageError(ErrorCode::kUnavailable, "storage unavailable", "storage is shutting down")));
    return;
  }

  auto callback = std::make_shared<PutCallback>(std::move(done));
  auto task = [this, key = std::move(key), bytes = std::move(bytes), callback]() mutable {
    DoPut(std::move(key), std::move(bytes),
          [callback](Result<StoredObject> result) { (*callback)(std::move(result)); });
  };
  if (!executor_->Submit(std::move(task))) {
    (*callback)(Result<StoredObject>::Err(
        StorageError(ErrorCode::kResourceExhausted, "storage busy", "storage queue is full")));
  }
}

void LocalFileStorage::Delete(ObjectKey key, DeleteCallback done) {
  if (stopped_.load() || !executor_) {
    done(Status::Err(
        StorageError(ErrorCode::kUnavailable, "storage unavailable", "storage is shutting down")));
    return;
  }
  auto callback = std::make_shared<DeleteCallback>(std::move(done));
  auto task = [this, key = std::move(key), callback]() mutable {
    DoDelete(std::move(key), [callback](Status status) { (*callback)(std::move(status)); });
  };
  if (!executor_->Submit(std::move(task))) {
    (*callback)(Status::Err(
        StorageError(ErrorCode::kResourceExhausted, "storage busy", "storage queue is full")));
  }
}

void LocalFileStorage::Stat(ObjectKey key, StatCallback done) {
  if (stopped_.load() || !executor_) {
    done(Result<ObjectStat>::Err(
        StorageError(ErrorCode::kUnavailable, "storage unavailable", "storage is shutting down")));
    return;
  }
  auto callback = std::make_shared<StatCallback>(std::move(done));
  auto task = [this, key = std::move(key), callback]() mutable {
    DoStat(std::move(key),
           [callback](Result<ObjectStat> result) { (*callback)(std::move(result)); });
  };
  if (!executor_->Submit(std::move(task))) {
    (*callback)(Result<ObjectStat>::Err(
        StorageError(ErrorCode::kResourceExhausted, "storage busy", "storage queue is full")));
  }
}

std::string LocalFileStorage::PublicUrl(const ObjectKey& key) const {
  return public_base_ + "/" + key.value();
}

void LocalFileStorage::DoPut(ObjectKey key, std::string bytes, PutCallback done) {
  const std::filesystem::path final_path = root_ / key.value();
  std::filesystem::path temporary;
  int fd = -1;

  auto fail = [this, &fd, &temporary, &done](const Error& error) {
    if (fd >= 0) {
      fs_.Close(fd);
      fd = -1;
    }
    if (!temporary.empty()) {
      fs_.Unlink(temporary);
    }
    done(Result<StoredObject>::Err(error));
  };

  const auto existing = fs_.Stat(final_path);
  if (existing.ok()) {
    fail(StorageError(ErrorCode::kConflict, "object exists", "object key already exists"));
    return;
  }
  if (existing.error().code != ErrorCode::kNotFound) {
    fail(existing.error());
    return;
  }

  const Status parent_created = fs_.CreateDirectories(final_path.parent_path(), 0755);
  if (!parent_created.ok()) {
    fail(parent_created.error());
    return;
  }

  Result<std::string> random_bytes = Result<std::string>::Err(
      StorageError(ErrorCode::kInternal, "storage error", "random source unavailable"));
  {
    // The port does not require IRandom implementations to be thread-safe.
    std::lock_guard<std::mutex> lock(random_mutex_);
    random_bytes = random_.Bytes(16);
  }
  if (!random_bytes.ok()) {
    fail(random_bytes.error());
    return;
  }
  temporary = tmp_dir_ / HexEncode(random_bytes.value());

  // Object bytes are public by URL and must be readable by Nginx. Group/other
  // write access stays off; the temporary directory itself remains 0700.
  auto opened = fs_.OpenExclusive(temporary, 0644);
  if (!opened.ok()) {
    fail(opened.error());
    return;
  }
  fd = opened.value();

  const Status written = fs_.WriteAll(fd, bytes);
  if (!written.ok()) {
    fail(written.error());
    return;
  }
  const Status synced = fs_.Fsync(fd);
  if (!synced.ok()) {
    fail(synced.error());
    return;
  }
  const Status closed = fs_.Close(fd);
  fd = -1;
  if (!closed.ok()) {
    fail(closed.error());
    return;
  }

  const Status renamed = fs_.Rename(temporary, final_path);
  if (!renamed.ok()) {
    fail(renamed.error());
    return;
  }
  temporary.clear();

  const Status dir_synced = fs_.FsyncDirectory(final_path.parent_path());
  if (!dir_synced.ok()) {
    fs_.Unlink(final_path);
    fail(dir_synced.error());
    return;
  }

  done(Result<StoredObject>::Ok(
      StoredObject{key.value(), PublicUrl(key), static_cast<uint64_t>(bytes.size())}));
}

void LocalFileStorage::DoDelete(ObjectKey key, DeleteCallback done) {
  const Status deleted = fs_.Unlink(root_ / key.value());
  done(deleted);
}

void LocalFileStorage::DoStat(ObjectKey key, StatCallback done) {
  auto stat = fs_.Stat(root_ / key.value());
  if (!stat.ok()) {
    done(Result<ObjectStat>::Err(stat.error()));
    return;
  }
  done(Result<ObjectStat>::Ok(ObjectStat{stat.value().size, stat.value().modified_at}));
}

}  // namespace imagenote

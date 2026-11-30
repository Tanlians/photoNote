#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_FILE_SYSTEM_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_FILE_SYSTEM_H_

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string_view>

#include "platform/storage/posix_file_system.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {

// Delegating file system with deterministic failure injection and a write
// gate for exercising bounded-queue behavior.
class FakeFileSystem final : public IFileSystem {
 public:
  bool fail_write = false;
  bool fail_fsync = false;
  bool fail_rename = false;
  bool fail_dir_fsync = false;

  void BlockWrites() {
    std::lock_guard<std::mutex> lock(write_mutex_);
    block_writes_ = true;
  }

  void ReleaseWrites() {
    {
      std::lock_guard<std::mutex> lock(write_mutex_);
      block_writes_ = false;
    }
    write_cv_.notify_all();
  }

  bool WaitUntilWriteBlocked(std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lock(write_mutex_);
    return write_cv_.wait_for(lock, timeout, [this] { return blocked_writes_ > 0; });
  }

  Result<int> OpenExclusive(const std::filesystem::path& path, int mode) override {
    return inner_.OpenExclusive(path, mode);
  }

  Status WriteAll(int fd, std::string_view data) override {
    {
      std::unique_lock<std::mutex> lock(write_mutex_);
      if (block_writes_) {
        ++blocked_writes_;
        write_cv_.notify_all();
        write_cv_.wait(lock, [this] { return !block_writes_; });
        --blocked_writes_;
      }
    }
    if (fail_write) {
      return Status::Err(Error{ErrorCode::kInternal, "injected write failure", "", ""});
    }
    return inner_.WriteAll(fd, data);
  }

  Status Fsync(int fd) override {
    if (fail_fsync) {
      return Status::Err(Error{ErrorCode::kInternal, "injected fsync failure", "", ""});
    }
    return inner_.Fsync(fd);
  }

  Status Close(int fd) override {
    return inner_.Close(fd);
  }

  Status Rename(const std::filesystem::path& from, const std::filesystem::path& to) override {
    if (fail_rename) {
      return Status::Err(Error{ErrorCode::kInternal, "injected rename failure", "", ""});
    }
    return inner_.Rename(from, to);
  }

  Status Unlink(const std::filesystem::path& path) override {
    return inner_.Unlink(path);
  }

  Result<FileStat> Stat(const std::filesystem::path& path) override {
    return inner_.Stat(path);
  }

  Status CreateDirectories(const std::filesystem::path& path, int mode) override {
    return inner_.CreateDirectories(path, mode);
  }

  Status FsyncDirectory(const std::filesystem::path& path) override {
    if (fail_dir_fsync) {
      return Status::Err(Error{ErrorCode::kInternal, "injected directory fsync failure", "", ""});
    }
    return inner_.FsyncDirectory(path);
  }

  Result<std::filesystem::path> Canonicalize(const std::filesystem::path& path) override {
    return inner_.Canonicalize(path);
  }

 private:
  PosixFileSystem inner_;
  std::mutex write_mutex_;
  std::condition_variable write_cv_;
  bool block_writes_ = false;
  int blocked_writes_ = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_FILE_SYSTEM_H_

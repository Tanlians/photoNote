#ifndef IMAGENOTE_PLATFORM_STORAGE_FILE_SYSTEM_H_
#define IMAGENOTE_PLATFORM_STORAGE_FILE_SYSTEM_H_

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string_view>

#include "shared/result.h"

namespace imagenote {

struct FileStat {
  uint64_t size = 0;
  std::chrono::system_clock::time_point modified_at;
};

// Low-level file operations used by LocalFileStorage. Tests inject a faulty
// implementation to exercise cleanup paths.
class IFileSystem {
 public:
  virtual ~IFileSystem() = default;

  virtual Result<int> OpenExclusive(const std::filesystem::path& path, int mode) = 0;
  virtual Status WriteAll(int fd, std::string_view data) = 0;
  virtual Status Fsync(int fd) = 0;
  virtual Status Close(int fd) = 0;
  virtual Status Rename(const std::filesystem::path& from, const std::filesystem::path& to) = 0;
  virtual Status Unlink(const std::filesystem::path& path) = 0;
  virtual Result<FileStat> Stat(const std::filesystem::path& path) = 0;
  virtual Status CreateDirectories(const std::filesystem::path& path, int mode) = 0;
  virtual Status FsyncDirectory(const std::filesystem::path& path) = 0;
  virtual Result<std::filesystem::path> Canonicalize(const std::filesystem::path& path) = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_STORAGE_FILE_SYSTEM_H_

#ifndef IMAGENOTE_PLATFORM_STORAGE_POSIX_FILE_SYSTEM_H_
#define IMAGENOTE_PLATFORM_STORAGE_POSIX_FILE_SYSTEM_H_

#include "platform/storage/file_system.h"

namespace imagenote {

class PosixFileSystem final : public IFileSystem {
 public:
  Result<int> OpenExclusive(const std::filesystem::path& path, int mode) override;
  Status WriteAll(int fd, std::string_view data) override;
  Status Fsync(int fd) override;
  Status Close(int fd) override;
  Status Rename(const std::filesystem::path& from, const std::filesystem::path& to) override;
  Status Unlink(const std::filesystem::path& path) override;
  Result<FileStat> Stat(const std::filesystem::path& path) override;
  Status CreateDirectories(const std::filesystem::path& path, int mode) override;
  Status FsyncDirectory(const std::filesystem::path& path) override;
  Result<std::filesystem::path> Canonicalize(const std::filesystem::path& path) override;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_STORAGE_POSIX_FILE_SYSTEM_H_

#include "platform/storage/posix_file_system.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <string>
#include <system_error>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace {

Error FileSystemError(std::string message, std::string detail) {
  return Error{ErrorCode::kInternal, std::move(message), std::move(detail), ""};
}

Status ErrnoStatus(const char* operation, int error_number) {
  return Status::Err(FileSystemError("storage error",
                                     std::string(operation) + ": " + std::strerror(error_number)));
}

}  // namespace

Result<int> PosixFileSystem::OpenExclusive(const std::filesystem::path& path, int mode) {
  const int fd = ::open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC | O_NOFOLLOW, mode);
  if (fd < 0) {
    return Result<int>::Err(
        FileSystemError("storage error", "open exclusive: " + std::string(std::strerror(errno))));
  }
  return Result<int>::Ok(fd);
}

Status PosixFileSystem::WriteAll(int fd, std::string_view data) {
  std::size_t written = 0;
  while (written < data.size()) {
    const ssize_t result = ::write(fd, data.data() + written, data.size() - written);
    if (result < 0) {
      if (errno == EINTR) {
        continue;
      }
      return ErrnoStatus("write", errno);
    }
    if (result == 0) {
      return Status::Err(FileSystemError("storage error", "short write"));
    }
    written += static_cast<std::size_t>(result);
  }
  return Status::Ok();
}

Status PosixFileSystem::Fsync(int fd) {
  if (::fsync(fd) != 0) {
    return ErrnoStatus("fsync", errno);
  }
  return Status::Ok();
}

Status PosixFileSystem::Close(int fd) {
  if (::close(fd) != 0) {
    return ErrnoStatus("close", errno);
  }
  return Status::Ok();
}

Status PosixFileSystem::Rename(const std::filesystem::path& from, const std::filesystem::path& to) {
  if (::rename(from.c_str(), to.c_str()) != 0) {
    return ErrnoStatus("rename", errno);
  }
  return Status::Ok();
}

Status PosixFileSystem::Unlink(const std::filesystem::path& path) {
  if (::unlink(path.c_str()) != 0) {
    if (errno == ENOENT) {
      return Status::Ok();
    }
    return ErrnoStatus("unlink", errno);
  }
  return Status::Ok();
}

Result<FileStat> PosixFileSystem::Stat(const std::filesystem::path& path) {
  struct stat info;
  if (::lstat(path.c_str(), &info) != 0) {
    if (errno == ENOENT) {
      return Result<FileStat>::Err(
          Error{ErrorCode::kNotFound, "object not found", "stat: no such file", ""});
    }
    return Result<FileStat>::Err(
        FileSystemError("storage error", "stat: " + std::string(std::strerror(errno))));
  }
  if (!S_ISREG(info.st_mode)) {
    return Result<FileStat>::Err(
        Error{ErrorCode::kInvalidArgument, "storage error", "path is not a regular file", ""});
  }

  const auto duration =
      std::chrono::seconds(info.st_mtim.tv_sec) + std::chrono::nanoseconds(info.st_mtim.tv_nsec);
  FileStat result;
  result.size = static_cast<uint64_t>(info.st_size);
  result.modified_at = std::chrono::system_clock::time_point(duration);
  return Result<FileStat>::Ok(result);
}

Status PosixFileSystem::CreateDirectories(const std::filesystem::path& path, int mode) {
  std::error_code error;
  std::filesystem::create_directories(path, error);
  if (error) {
    return Status::Err(FileSystemError("storage error", "create directories: " + error.message()));
  }
  std::filesystem::permissions(path, static_cast<std::filesystem::perms>(mode),
                               std::filesystem::perm_options::replace, error);
  if (error) {
    return Status::Err(
        FileSystemError("storage error", "set directory permissions: " + error.message()));
  }
  return Status::Ok();
}

Status PosixFileSystem::FsyncDirectory(const std::filesystem::path& path) {
  const int fd = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd < 0) {
    return ErrnoStatus("open directory", errno);
  }
  const Status synced = Fsync(fd);
  const Status closed = Close(fd);
  if (!synced.ok()) {
    return synced;
  }
  return closed;
}

Result<std::filesystem::path> PosixFileSystem::Canonicalize(const std::filesystem::path& path) {
  std::error_code error;
  const std::filesystem::path canonical = std::filesystem::canonical(path, error);
  if (error) {
    return Result<std::filesystem::path>::Err(
        FileSystemError("storage error", "canonicalize: " + error.message()));
  }
  return Result<std::filesystem::path>::Ok(canonical);
}

}  // namespace imagenote

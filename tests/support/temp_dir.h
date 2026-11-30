#ifndef IMAGENOTE_TESTS_SUPPORT_TEMP_DIR_H_
#define IMAGENOTE_TESTS_SUPPORT_TEMP_DIR_H_

#include <atomic>
#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace imagenote {

// RAII owner of a unique temporary directory. The directory and everything
// below it is removed on destruction; errors during cleanup are ignored.
class TempDir {
 public:
  TempDir() {
    const std::filesystem::path base = std::filesystem::temp_directory_path();
    static std::atomic<unsigned long long> counter{0};
    std::random_device random;
    for (int attempt = 0; attempt < 100; ++attempt) {
      const std::string name =
          "imagenote_test_" + std::to_string(random()) + "_" + std::to_string(counter.fetch_add(1));
      const std::filesystem::path candidate = base / name;
      std::error_code error;
      if (std::filesystem::create_directory(candidate, error)) {
        path_ = candidate;
        return;
      }
    }
    throw std::runtime_error("failed to create unique temporary directory");
  }

  ~TempDir() {
    std::error_code error;
    std::filesystem::remove_all(path_, error);
  }

  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;
  TempDir(TempDir&&) = delete;
  TempDir& operator=(TempDir&&) = delete;

  const std::filesystem::path& path() const {
    return path_;
  }

  std::filesystem::path File(std::string_view name) const {
    return path_ / std::string(name);
  }

  std::filesystem::path WriteFile(std::string_view name, std::string_view contents) const {
    const std::filesystem::path file = File(name);
    std::ofstream output(file, std::ios::binary | std::ios::trunc);
    if (!output) {
      throw std::runtime_error("failed to create temporary file");
    }
    if (!contents.empty()) {
      output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    }
    if (!output) {
      throw std::runtime_error("failed to write temporary file");
    }
    return file;
  }

 private:
  std::filesystem::path path_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_TEMP_DIR_H_

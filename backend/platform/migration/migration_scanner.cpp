#include "platform/migration/migration_scanner.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "platform/crypto/sha256.h"
#include "shared/error.h"

namespace imagenote {
namespace {

constexpr std::uintmax_t kMaxMigrationBytes = 1024 * 1024;
const std::regex& MigrationNamePattern() {
  static const std::regex pattern(R"(^([0-9]{4})_([a-z0-9_]+)\.up\.sql$)");
  return pattern;
}

Error ScanError(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid migration", std::move(detail), ""};
}

Result<std::string> ReadFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    return Result<std::string>::Err(ScanError("cannot read " + path.string()));
  }
  std::ostringstream buffer;
  buffer << input.rdbuf();
  if (input.bad()) {
    return Result<std::string>::Err(ScanError("cannot read " + path.string()));
  }
  return Result<std::string>::Ok(buffer.str());
}

}  // namespace

Result<std::vector<MigrationFile>> MigrationScanner::Scan(const std::filesystem::path& directory) {
  std::error_code error;
  if (!std::filesystem::exists(directory, error) || error) {
    return Result<std::vector<MigrationFile>>::Err(
        ScanError("migration directory does not exist: " + directory.string()));
  }
  if (!std::filesystem::is_directory(directory, error) || error) {
    return Result<std::vector<MigrationFile>>::Err(
        ScanError("migration path is not a directory: " + directory.string()));
  }

  std::vector<MigrationFile> migrations;
  std::filesystem::directory_iterator iterator(directory, error);
  if (error) {
    return Result<std::vector<MigrationFile>>::Err(
        ScanError("cannot list migration directory: " + error.message()));
  }

  for (const std::filesystem::directory_entry& entry : iterator) {
    const std::string filename = entry.path().filename().string();
    std::smatch match;
    if (!std::regex_match(filename, match, MigrationNamePattern())) {
      continue;
    }

    if (entry.is_symlink()) {
      return Result<std::vector<MigrationFile>>::Err(
          ScanError("migration must not be a symlink: " + filename));
    }
    if (!entry.is_regular_file()) {
      return Result<std::vector<MigrationFile>>::Err(
          ScanError("migration is not a regular file: " + filename));
    }

    const std::uintmax_t size = entry.file_size(error);
    if (error) {
      return Result<std::vector<MigrationFile>>::Err(
          ScanError("cannot stat migration " + filename + ": " + error.message()));
    }
    if (size > kMaxMigrationBytes) {
      return Result<std::vector<MigrationFile>>::Err(
          ScanError("migration exceeds 1MB: " + filename));
    }

    auto content = ReadFile(entry.path());
    if (!content.ok()) {
      return Result<std::vector<MigrationFile>>::Err(content.error());
    }

    MigrationFile migration;
    migration.version = std::stoull(match[1].str());
    migration.name = match[2].str();
    migration.path = entry.path();
    migration.checksum = Sha256Hex(content.value());
    if (migration.checksum.empty()) {
      return Result<std::vector<MigrationFile>>::Err(
          ScanError("cannot hash migration: " + filename));
    }
    migration.sql = std::move(content).value();
    migrations.push_back(std::move(migration));
  }

  std::sort(
      migrations.begin(), migrations.end(),
      [](const MigrationFile& lhs, const MigrationFile& rhs) { return lhs.version < rhs.version; });

  std::set<uint64_t> versions;
  for (const MigrationFile& migration : migrations) {
    if (!versions.insert(migration.version).second) {
      return Result<std::vector<MigrationFile>>::Err(
          ScanError("duplicate migration version: " + std::to_string(migration.version)));
    }
  }

  return Result<std::vector<MigrationFile>>::Ok(std::move(migrations));
}

}  // namespace imagenote

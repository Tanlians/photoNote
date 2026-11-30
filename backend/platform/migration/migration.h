#ifndef IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_H_
#define IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_H_

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "shared/result.h"

namespace imagenote {

struct MigrationFile {
  uint64_t version = 0;
  std::string name;
  std::filesystem::path path;
  std::string checksum;
  std::string sql;
};

struct AppliedMigration {
  uint64_t version = 0;
  std::string name;
  std::string checksum;
};

class IMigrationStore {
 public:
  virtual ~IMigrationStore() = default;

  virtual Status EnsureSchemaTable() = 0;
  virtual Result<std::vector<AppliedMigration>> ListApplied() = 0;
  virtual Status Apply(const MigrationFile& file, std::string_view sql) = 0;
  virtual Result<bool> TryAcquireLock(std::chrono::seconds timeout) = 0;
  virtual Status ReleaseLock() = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_H_

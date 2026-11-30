#ifndef IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_SCANNER_H_
#define IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_SCANNER_H_

#include <filesystem>
#include <vector>

#include "platform/migration/migration.h"
#include "shared/result.h"

namespace imagenote {

class MigrationScanner {
 public:
  // Reads and validates all *.up.sql files in `directory`. Files must be named
  // NNNN_name.up.sql, contain exactly one trusted SQL statement, be at most
  // 1MB, and not be symlinks. Results are sorted by version.
  static Result<std::vector<MigrationFile>> Scan(const std::filesystem::path& directory);
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_SCANNER_H_

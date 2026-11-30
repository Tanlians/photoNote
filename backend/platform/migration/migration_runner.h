#ifndef IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_RUNNER_H_
#define IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_RUNNER_H_

#include <filesystem>

#include "platform/migration/migration.h"
#include "shared/logging.h"
#include "shared/result.h"

namespace imagenote {

class MigrationRunner {
 public:
  MigrationRunner(IMigrationStore& store, ILogger& logger);

  Status Up(const std::filesystem::path& migrations_dir);
  Status Report(const std::filesystem::path& migrations_dir);

 private:
  IMigrationStore& store_;
  ILogger& logger_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MIGRATION_MIGRATION_RUNNER_H_

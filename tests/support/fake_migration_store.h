#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_MIGRATION_STORE_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_MIGRATION_STORE_H_

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "platform/migration/migration.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {

class FakeMigrationStore final : public IMigrationStore {
 public:
  Status EnsureSchemaTable() override {
    if (fail_ensure) {
      return Status::Err(Error{ErrorCode::kUnavailable, "fake ensure failure", "", ""});
    }
    return Status::Ok();
  }

  Result<std::vector<AppliedMigration>> ListApplied() override {
    return Result<std::vector<AppliedMigration>>::Ok(applied);
  }

  Status Apply(const MigrationFile& file, std::string_view) override {
    if (fail_apply) {
      return Status::Err(Error{ErrorCode::kInternal, "fake apply failure", "", ""});
    }
    applied.push_back(AppliedMigration{file.version, file.name, file.checksum});
    std::sort(applied.begin(), applied.end(),
              [](const AppliedMigration& lhs, const AppliedMigration& rhs) {
                return lhs.version < rhs.version;
              });
    return Status::Ok();
  }

  Result<bool> TryAcquireLock(std::chrono::seconds) override {
    if (!lock_available || lock_held) {
      return Result<bool>::Ok(false);
    }
    lock_held = true;
    return Result<bool>::Ok(true);
  }

  Status ReleaseLock() override {
    lock_held = false;
    return Status::Ok();
  }

  std::vector<AppliedMigration> applied;
  bool lock_available = true;
  bool lock_held = false;
  bool fail_ensure = false;
  bool fail_apply = false;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_MIGRATION_STORE_H_

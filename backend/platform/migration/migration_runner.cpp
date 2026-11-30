#include "platform/migration/migration_runner.h"

#include <chrono>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "platform/migration/migration_scanner.h"
#include "shared/error.h"

namespace imagenote {
namespace {

Error MigrationStateError(std::string detail) {
  return Error{ErrorCode::kInternal, "invalid migration state", std::move(detail), ""};
}

}  // namespace

MigrationRunner::MigrationRunner(IMigrationStore& store, ILogger& logger)
    : store_(store), logger_(logger) {
}

Status MigrationRunner::Up(const std::filesystem::path& migrations_dir) {
  const Status ensured = store_.EnsureSchemaTable();
  if (!ensured.ok()) {
    return ensured;
  }

  auto lock = store_.TryAcquireLock(std::chrono::seconds(10));
  if (!lock.ok()) {
    return Status::Err(lock.error());
  }
  if (!lock.value()) {
    return Status::Err(Error{ErrorCode::kUnavailable, "migration lock unavailable",
                             "another migration is running", ""});
  }

  bool locked = true;
  auto release = [this, &locked]() {
    if (!locked) {
      return Status::Ok();
    }
    locked = false;
    return store_.ReleaseLock();
  };
  auto finish = [&release](Status status) {
    const Status released = release();
    if (status.ok() && !released.ok()) {
      return released;
    }
    return status;
  };

  auto scanned = MigrationScanner::Scan(migrations_dir);
  if (!scanned.ok()) {
    return finish(Status::Err(scanned.error()));
  }

  auto listed = store_.ListApplied();
  if (!listed.ok()) {
    return finish(Status::Err(listed.error()));
  }

  std::map<uint64_t, MigrationFile> files;
  for (const MigrationFile& file : scanned.value()) {
    files.emplace(file.version, file);
  }

  std::map<uint64_t, AppliedMigration> applied;
  for (const AppliedMigration& migration : listed.value()) {
    const auto file = files.find(migration.version);
    if (file == files.end()) {
      return finish(Status::Err(MigrationStateError("applied migration has no file: " +
                                                    std::to_string(migration.version))));
    }
    if (file->second.checksum != migration.checksum) {
      return finish(Status::Err(MigrationStateError("applied migration checksum changed: " +
                                                    std::to_string(migration.version))));
    }
    applied.emplace(migration.version, migration);
  }

  for (const auto& entry : files) {
    const MigrationFile& file = entry.second;
    if (applied.find(file.version) != applied.end()) {
      continue;
    }
    const Status applied_status = store_.Apply(file, file.sql);
    if (!applied_status.ok()) {
      return finish(applied_status);
    }
    logger_.Log(LogLevel::kInfo, "migration_applied",
                {{"version", std::to_string(file.version)}, {"name", file.name}});
  }

  return finish(Status::Ok());
}

Status MigrationRunner::Report(const std::filesystem::path& migrations_dir) {
  const Status ensured = store_.EnsureSchemaTable();
  if (!ensured.ok()) {
    return ensured;
  }

  auto scanned = MigrationScanner::Scan(migrations_dir);
  if (!scanned.ok()) {
    return Status::Err(scanned.error());
  }
  auto listed = store_.ListApplied();
  if (!listed.ok()) {
    return Status::Err(listed.error());
  }

  std::map<uint64_t, MigrationFile> files;
  for (const MigrationFile& file : scanned.value()) {
    files.emplace(file.version, file);
  }
  std::map<uint64_t, AppliedMigration> applied;
  for (const AppliedMigration& migration : listed.value()) {
    applied.emplace(migration.version, migration);
  }

  for (const auto& entry : applied) {
    const MigrationFile* file = nullptr;
    const auto found = files.find(entry.first);
    if (found != files.end()) {
      file = &found->second;
    }
    if (file == nullptr) {
      return Status::Err(
          MigrationStateError("applied migration has no file: " + std::to_string(entry.first)));
    }
    if (file->checksum != entry.second.checksum) {
      return Status::Err(MigrationStateError("applied migration checksum changed: " +
                                             std::to_string(entry.first)));
    }
  }

  std::size_t pending = 0;
  for (const auto& entry : files) {
    if (applied.find(entry.first) == applied.end()) {
      ++pending;
      logger_.Log(LogLevel::kInfo, "migration_pending",
                  {{"version", std::to_string(entry.second.version)}, {"name", entry.second.name}});
    }
  }
  logger_.Log(LogLevel::kInfo, "migration_report",
              {{"applied", std::to_string(applied.size())}, {"pending", std::to_string(pending)}});
  return Status::Ok();
}

}  // namespace imagenote

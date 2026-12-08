#include "platform/migration/mysql_migration_store.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shared/error.h"

namespace imagenote {
namespace {

constexpr char kSchemaTableSuffix[] =
    " ("
    "version BIGINT UNSIGNED NOT NULL,"
    "name VARCHAR(191) NOT NULL,"
    "checksum CHAR(64) NOT NULL,"
    "applied_at TIMESTAMP(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6),"
    "execution_ms INT UNSIGNED NOT NULL DEFAULT 0,"
    "PRIMARY KEY (version),"
    "UNIQUE KEY uk_schema_migrations_name (name)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci";

constexpr char kLockName[] = "imagenote_migrate";

bool ValidTableName(const std::string& name) {
  if (name.empty() || name.size() > 64) return false;
  for (const char c : name) {
    const bool ok =
        (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    if (!ok) return false;
  }
  return true;
}

Error StoreError(std::string message, std::string detail) {
  return Error{ErrorCode::kUnavailable, std::move(message), std::move(detail), ""};
}

Status ToStatus(const Result<MySqlResult>& result) {
  return result.ok() ? Status::Ok() : Status::Err(result.error());
}

}  // namespace

MySqlMigrationStore::MySqlMigrationStore(IMySqlClient& client, std::string table_name)
    : client_(client), table_name_(std::move(table_name)) {
  if (!ValidTableName(table_name_)) {
    table_name_ = "schema_migrations";
  }
}

MySqlMigrationStore::~MySqlMigrationStore() {
  if (lock_session_) {
    lock_session_->Rollback();
  }
}

Status MySqlMigrationStore::EnsureSchemaTable() {
  return ToStatus(
      client_.Query(std::string("CREATE TABLE IF NOT EXISTS ") + table_name_ + kSchemaTableSuffix));
}

Result<std::vector<AppliedMigration>> MySqlMigrationStore::ListApplied() {
  auto result =
      client_.Query("SELECT version, name, checksum FROM " + table_name_ + " ORDER BY version");
  if (!result.ok()) {
    return Result<std::vector<AppliedMigration>>::Err(result.error());
  }

  std::vector<AppliedMigration> applied;
  for (const MySqlRow& row : result.value().rows) {
    if (row.fields.size() < 3 || row.fields[0].is_null || row.fields[1].is_null ||
        row.fields[2].is_null) {
      return Result<std::vector<AppliedMigration>>::Err(Error{
          ErrorCode::kInternal, "invalid migration state", "malformed schema_migrations row", ""});
    }
    AppliedMigration entry;
    try {
      entry.version = std::stoull(row.fields[0].value);
    } catch (...) {
      return Result<std::vector<AppliedMigration>>::Err(
          Error{ErrorCode::kInternal, "invalid migration state",
                "invalid schema_migrations version", ""});
    }
    entry.name = row.fields[1].value;
    entry.checksum = row.fields[2].value;
    applied.push_back(std::move(entry));
  }
  return Result<std::vector<AppliedMigration>>::Ok(std::move(applied));
}

Status MySqlMigrationStore::Apply(const MigrationFile& file, std::string_view sql) {
  const auto started = std::chrono::steady_clock::now();
  const auto executed = client_.Query(sql);
  if (!executed.ok()) {
    return Status::Err(executed.error());
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - started);

  std::vector<MySqlParam> params{static_cast<uint64_t>(file.version), file.name, file.checksum,
                                 static_cast<int64_t>(elapsed.count())};
  const auto recorded = client_.Execute(
      "INSERT INTO " + table_name_ + "(version, name, checksum, execution_ms) VALUES (?, ?, ?, ?)",
      params);
  if (!recorded.ok()) {
    return Status::Err(recorded.error());
  }
  return Status::Ok();
}

Result<bool> MySqlMigrationStore::TryAcquireLock(std::chrono::seconds timeout) {
  if (lock_session_) {
    return Result<bool>::Err(
        Error{ErrorCode::kConflict, "migration lock already held", "lock session active", ""});
  }

  auto session = client_.BeginTransaction(false);
  if (!session.ok()) {
    return Result<bool>::Err(session.error());
  }

  const auto locked = session.value()->Execute(
      "SELECT GET_LOCK(?, ?)", {std::string(kLockName), static_cast<int64_t>(timeout.count())});
  if (!locked.ok()) {
    session.value()->Rollback();
    return Result<bool>::Err(locked.error());
  }
  if (locked.value().rows.size() != 1 || locked.value().rows[0].fields.empty() ||
      locked.value().rows[0].fields[0].is_null) {
    session.value()->Rollback();
    return Result<bool>::Err(
        StoreError("migration lock failed", "GET_LOCK returned no usable value"));
  }

  long long acquired = 0;
  try {
    acquired = std::stoll(locked.value().rows[0].fields[0].value);
  } catch (...) {
    session.value()->Rollback();
    return Result<bool>::Err(
        StoreError("migration lock failed", "GET_LOCK returned a non-numeric value"));
  }

  if (acquired != 1) {
    session.value()->Rollback();
    return Result<bool>::Ok(false);
  }

  lock_session_ = std::move(session).value();
  return Result<bool>::Ok(true);
}

Status MySqlMigrationStore::ReleaseLock() {
  if (!lock_session_) {
    return Status::Ok();
  }

  const auto released = lock_session_->Execute("SELECT RELEASE_LOCK(?)", {std::string(kLockName)});
  Status result = released.ok() ? Status::Ok() : Status::Err(released.error());
  const Status committed = lock_session_->Commit();
  if (result.ok() && !committed.ok()) {
    result = committed;
  }
  lock_session_.reset();
  return result;
}

}  // namespace imagenote

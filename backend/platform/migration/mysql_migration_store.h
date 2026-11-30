#ifndef IMAGENOTE_PLATFORM_MIGRATION_MYSQL_MIGRATION_STORE_H_
#define IMAGENOTE_PLATFORM_MIGRATION_MYSQL_MIGRATION_STORE_H_

#include <memory>

#include "platform/migration/migration.h"
#include "platform/mysql/mysql_client.h"

namespace imagenote {

// MySQL-backed migration bookkeeping. The advisory lock is held on a pinned
// pooled transaction socket; schema_migrations reads/writes and migration SQL
// use the normal pooled client.
class MySqlMigrationStore final : public IMigrationStore {
 public:
  explicit MySqlMigrationStore(IMySqlClient& client);
  ~MySqlMigrationStore() override;

  MySqlMigrationStore(const MySqlMigrationStore&) = delete;
  MySqlMigrationStore& operator=(const MySqlMigrationStore&) = delete;

  Status EnsureSchemaTable() override;
  Result<std::vector<AppliedMigration>> ListApplied() override;
  Status Apply(const MigrationFile& file, std::string_view sql) override;
  Result<bool> TryAcquireLock(std::chrono::seconds timeout) override;
  Status ReleaseLock() override;

 private:
  IMySqlClient& client_;
  std::unique_ptr<IMySqlTransaction> lock_session_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MIGRATION_MYSQL_MIGRATION_STORE_H_

#ifndef IMAGENOTE_PLATFORM_MYSQL_MYSQL_CLIENT_H_
#define IMAGENOTE_PLATFORM_MYSQL_MYSQL_CLIENT_H_

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "platform/config/app_config.h"
#include "platform/mysql/mysql_types.h"
#include "shared/logging.h"
#include "shared/result.h"

namespace imagenote {

class IMySqlTransaction {
 public:
  virtual ~IMySqlTransaction() = default;

  virtual Result<MySqlResult> Execute(std::string_view sql,
                                      const std::vector<MySqlParam>& params) = 0;
  virtual Status Commit() = 0;
  virtual Status Rollback() = 0;
};

class IMySqlClient {
 public:
  virtual ~IMySqlClient() = default;

  // Trusted, constant SQL only (health checks, migrations). Never pass user
  // input here; use Execute with bound parameters for data.
  virtual Result<MySqlResult> Query(std::string_view trusted_sql) = 0;

  // Executes a prepared statement with '?' placeholders. The parameter count
  // must match the statement's placeholder count.
  virtual Result<MySqlResult> Execute(std::string_view sql,
                                      const std::vector<MySqlParam>& params) = 0;
  virtual Result<std::unique_ptr<IMySqlTransaction>> BeginTransaction(bool read_only) = 0;
  virtual Status Ping() = 0;
};

class MySqlClient final : public IMySqlClient {
 public:
  static Result<std::unique_ptr<MySqlClient>> Create(const MySqlConfig& config, ILogger& logger);

  ~MySqlClient() override;

  MySqlClient(const MySqlClient&) = delete;
  MySqlClient& operator=(const MySqlClient&) = delete;

  Result<MySqlResult> Query(std::string_view trusted_sql) override;
  Result<MySqlResult> Execute(std::string_view sql, const std::vector<MySqlParam>& params) override;
  Result<std::unique_ptr<IMySqlTransaction>> BeginTransaction(bool read_only) override;
  Status Ping() override;

 private:
  struct Impl;

  MySqlClient(std::unique_ptr<Impl> impl, ILogger& logger);

  std::unique_ptr<Impl> impl_;
  ILogger& logger_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MYSQL_MYSQL_CLIENT_H_

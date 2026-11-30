#include "platform/mysql/mysql_client.h"

#include <brpc/channel.h>
#include <brpc/policy/mysql/mysql.h>
#include <brpc/policy/mysql/mysql_authenticator.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "platform/mysql/mysql_error_mapper.h"
#include "shared/error.h"

namespace imagenote {
namespace {

constexpr std::size_t kMaxCachedStatements = 128;

std::string FieldToString(const brpc::MysqlReply::Field& field) {
  if (field.is_string()) {
    return field.string().as_string();
  }
  if (field.is_sbigint()) {
    return std::to_string(field.sbigint());
  }
  if (field.is_bigint()) {
    return std::to_string(field.bigint());
  }
  if (field.is_sinteger()) {
    return std::to_string(field.sinteger());
  }
  if (field.is_integer()) {
    return std::to_string(field.integer());
  }
  if (field.is_ssmall()) {
    return std::to_string(field.ssmall());
  }
  if (field.is_small()) {
    return std::to_string(field.small());
  }
  if (field.is_stiny()) {
    return std::to_string(field.stiny());
  }
  if (field.is_tiny()) {
    return std::to_string(field.tiny());
  }
  if (field.is_float32()) {
    return std::to_string(field.float32());
  }
  if (field.is_float64()) {
    return std::to_string(field.float64());
  }
  return {};
}

Status BindParams(brpc::MysqlRequest& request, const std::vector<MySqlParam>& params) {
  for (const MySqlParam& param : params) {
    const bool added = std::visit(
        [&request](const auto& value) -> bool {
          using T = std::decay_t<decltype(value)>;
          if constexpr (std::is_same_v<T, std::nullptr_t>) {
            return request.AddParam(butil::StringPiece());
          } else if constexpr (std::is_same_v<T, std::string>) {
            return request.AddParam(butil::StringPiece(value.data(), value.size()));
          } else {
            return request.AddParam(value);
          }
        },
        param);
    if (!added) {
      return Status::Err(
          Error{ErrorCode::kInternal, "database error", "failed to bind mysql parameter", ""});
    }
  }
  return Status::Ok();
}

Error MySqlError(ErrorCode code, std::string message, std::string detail) {
  return Error{code, std::move(message), std::move(detail), ""};
}

}  // namespace

struct MySqlClient::Impl {
  std::unique_ptr<brpc::policy::MysqlAuthenticator> auth;
  brpc::Channel channel;

  mutable std::mutex cache_mutex;
  std::unordered_map<std::string, std::shared_ptr<brpc::MysqlStatement>> statements;
  std::deque<std::string> statement_order;

  Result<std::shared_ptr<brpc::MysqlStatement>> GetStatement(std::string_view sql) {
    const std::string key(sql);
    {
      std::lock_guard<std::mutex> lock(cache_mutex);
      const auto found = statements.find(key);
      if (found != statements.end()) {
        return Result<std::shared_ptr<brpc::MysqlStatement>>::Ok(found->second);
      }
    }

    auto unique = brpc::NewMysqlStatement(channel, butil::StringPiece(sql.data(), sql.size()));
    if (!unique) {
      return Result<std::shared_ptr<brpc::MysqlStatement>>::Err(
          MySqlError(ErrorCode::kInternal, "database error", "failed to prepare statement"));
    }
    auto statement = std::shared_ptr<brpc::MysqlStatement>(std::move(unique));

    std::lock_guard<std::mutex> lock(cache_mutex);
    const auto found = statements.find(key);
    if (found != statements.end()) {
      return Result<std::shared_ptr<brpc::MysqlStatement>>::Ok(found->second);
    }
    while (statements.size() >= kMaxCachedStatements && !statement_order.empty()) {
      statements.erase(statement_order.front());
      statement_order.pop_front();
    }
    statements.emplace(key, statement);
    statement_order.push_back(key);
    return Result<std::shared_ptr<brpc::MysqlStatement>>::Ok(std::move(statement));
  }

  Result<MySqlResult> Call(brpc::MysqlRequest& request) {
    brpc::Controller controller;
    brpc::MysqlResponse response;
    channel.CallMethod(nullptr, &controller, &request, &response, nullptr);
    if (controller.Failed()) {
      return Result<MySqlResult>::Err(
          MySqlError(ErrorCode::kUnavailable, "database unavailable", "mysql rpc failed"));
    }
    if (response.reply_size() == 0) {
      return Result<MySqlResult>::Err(
          MySqlError(ErrorCode::kInternal, "database error", "empty mysql reply"));
    }

    const brpc::MysqlReply& reply = response.reply(0);
    if (reply.is_error()) {
      return Result<MySqlResult>::Err(MapMySqlError(reply.error().errcode()));
    }

    MySqlResult result;
    if (reply.is_ok()) {
      result.affected_rows = reply.ok().affect_row();
      result.last_insert_id = reply.ok().index();
      return Result<MySqlResult>::Ok(std::move(result));
    }
    if (!reply.is_resultset()) {
      return Result<MySqlResult>::Err(
          MySqlError(ErrorCode::kInternal, "database error", "unexpected mysql reply type"));
    }

    const uint64_t column_count = reply.column_count();
    for (uint64_t row_index = 0; row_index < reply.row_count(); ++row_index) {
      const brpc::MysqlReply::Row& row = reply.next();
      MySqlRow out;
      out.fields.reserve(row.field_count());
      for (uint64_t column_index = 0; column_index < row.field_count(); ++column_index) {
        const brpc::MysqlReply::Field& field = row.field(column_index);
        MySqlField copied;
        if (column_index < column_count) {
          copied.name = reply.column(column_index).name().as_string();
        }
        copied.is_null = field.is_nil();
        if (!copied.is_null) {
          copied.value = FieldToString(field);
        }
        out.fields.push_back(std::move(copied));
      }
      result.rows.push_back(std::move(out));
    }
    return Result<MySqlResult>::Ok(std::move(result));
  }

  class Transaction;
};

class MySqlClient::Impl::Transaction final : public IMySqlTransaction {
 public:
  Transaction(Impl& impl, brpc::MysqlTransactionUniquePtr tx) : impl_(impl), tx_(std::move(tx)) {
  }

  ~Transaction() override {
    if (tx_) {
      tx_->rollback();
      tx_.reset();
    }
  }

  Result<MySqlResult> Execute(std::string_view sql,
                              const std::vector<MySqlParam>& params) override {
    if (!tx_) {
      return Result<MySqlResult>::Err(
          MySqlError(ErrorCode::kInternal, "database error", "transaction is closed"));
    }
    auto statement = impl_.GetStatement(sql);
    if (!statement.ok()) {
      return Result<MySqlResult>::Err(statement.error());
    }
    if (params.size() != statement.value()->param_count()) {
      return Result<MySqlResult>::Err(MySqlError(
          ErrorCode::kInvalidArgument, "invalid SQL parameters", "parameter count mismatch"));
    }
    brpc::MysqlRequest request(tx_.get(), statement.value().get());
    const Status bound = BindParams(request, params);
    if (!bound.ok()) {
      return Result<MySqlResult>::Err(bound.error());
    }
    return impl_.Call(request);
  }

  Status Commit() override {
    if (!tx_) {
      return Status::Ok();
    }
    const bool committed = tx_->commit();
    tx_.reset();
    if (!committed) {
      return Status::Err(
          MySqlError(ErrorCode::kUnavailable, "database unavailable", "commit failed"));
    }
    return Status::Ok();
  }

  Status Rollback() override {
    if (!tx_) {
      return Status::Ok();
    }
    const bool rolled_back = tx_->rollback();
    tx_.reset();
    if (!rolled_back) {
      return Status::Err(
          MySqlError(ErrorCode::kUnavailable, "database unavailable", "rollback failed"));
    }
    return Status::Ok();
  }

 private:
  Impl& impl_;
  brpc::MysqlTransactionUniquePtr tx_;
};

MySqlClient::MySqlClient(std::unique_ptr<Impl> impl, ILogger& logger)
    : impl_(std::move(impl)), logger_(logger) {
}

MySqlClient::~MySqlClient() = default;

Result<std::unique_ptr<MySqlClient>> MySqlClient::Create(const MySqlConfig& config,
                                                         ILogger& logger) {
  if (config.connection_type != "pooled") {
    return Result<std::unique_ptr<MySqlClient>>::Err(
        MySqlError(ErrorCode::kInvalidArgument, "invalid mysql configuration",
                   "brpc mysql requires connection_type=pooled"));
  }

  auto impl = std::make_unique<Impl>();
  impl->auth = std::make_unique<brpc::policy::MysqlAuthenticator>(
      config.user, config.password, config.database, "", config.charset);

  brpc::ChannelOptions options;
  options.protocol = brpc::PROTOCOL_MYSQL;
  options.connection_type = config.connection_type;
  options.timeout_ms = config.timeout_ms;
  options.connect_timeout_ms = config.connect_timeout_ms;
  options.max_retry = 0;
  options.auth = impl->auth.get();

  if (impl->channel.Init(config.host.c_str(), config.port, &options) != 0) {
    return Result<std::unique_ptr<MySqlClient>>::Err(
        MySqlError(ErrorCode::kUnavailable, "database unavailable", "mysql channel init failed"));
  }

  return Result<std::unique_ptr<MySqlClient>>::Ok(
      std::unique_ptr<MySqlClient>(new MySqlClient(std::move(impl), logger)));
}

Result<MySqlResult> MySqlClient::Query(std::string_view trusted_sql) {
  if (trusted_sql.empty()) {
    return Result<MySqlResult>::Err(
        MySqlError(ErrorCode::kInvalidArgument, "invalid SQL", "empty SQL"));
  }
  brpc::MysqlRequest request;
  if (!request.Query(butil::StringPiece(trusted_sql.data(), trusted_sql.size()))) {
    return Result<MySqlResult>::Err(
        MySqlError(ErrorCode::kInternal, "database error", "failed to build mysql query"));
  }
  return impl_->Call(request);
}

Result<MySqlResult> MySqlClient::Execute(std::string_view sql,
                                         const std::vector<MySqlParam>& params) {
  if (sql.empty()) {
    return Result<MySqlResult>::Err(
        MySqlError(ErrorCode::kInvalidArgument, "invalid SQL", "empty SQL"));
  }
  auto statement = impl_->GetStatement(sql);
  if (!statement.ok()) {
    return Result<MySqlResult>::Err(statement.error());
  }
  if (params.size() != statement.value()->param_count()) {
    return Result<MySqlResult>::Err(MySqlError(
        ErrorCode::kInvalidArgument, "invalid SQL parameters", "parameter count mismatch"));
  }

  brpc::MysqlRequest request(statement.value().get());
  const Status bound = BindParams(request, params);
  if (!bound.ok()) {
    return Result<MySqlResult>::Err(bound.error());
  }
  return impl_->Call(request);
}

Result<std::unique_ptr<IMySqlTransaction>> MySqlClient::BeginTransaction(bool read_only) {
  brpc::MysqlTransactionOptions options;
  options.readonly = read_only;
  auto transaction = brpc::NewMysqlTransaction(impl_->channel, options);
  if (!transaction) {
    return Result<std::unique_ptr<IMySqlTransaction>>::Err(MySqlError(
        ErrorCode::kUnavailable, "database unavailable", "failed to begin mysql transaction"));
  }
  return Result<std::unique_ptr<IMySqlTransaction>>::Ok(
      std::unique_ptr<IMySqlTransaction>(new Impl::Transaction(*impl_, std::move(transaction))));
}

Status MySqlClient::Ping() {
  const auto result = Query("SELECT 1");
  if (!result.ok()) {
    return Status::Err(result.error());
  }
  return Status::Ok();
}

}  // namespace imagenote

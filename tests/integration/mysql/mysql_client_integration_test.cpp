#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "platform/config/app_config.h"
#include "platform/mysql/mysql_client.h"
#include "platform/mysql/mysql_types.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"

namespace imagenote {
namespace {

class NoopLogger final : public ILogger {
 public:
  bool Enabled(LogLevel) const override {
    return false;
  }
  void Log(LogLevel, std::string_view, std::initializer_list<LogField>) override {
  }
};

struct MySqlTestEnv {
  std::string host;
  uint16_t port = 0;
  std::string database;
  std::string user;
  std::string password;
};

bool LoadEnv(MySqlTestEnv* env) {
  const char* host = std::getenv("IMAGENOTE_TEST_MYSQL_HOST");
  const char* port = std::getenv("IMAGENOTE_TEST_MYSQL_PORT");
  const char* database = std::getenv("IMAGENOTE_TEST_MYSQL_DATABASE");
  const char* user = std::getenv("IMAGENOTE_TEST_MYSQL_USER");
  const char* password = std::getenv("IMAGENOTE_TEST_MYSQL_PASSWORD");
  if (host == nullptr || port == nullptr || database == nullptr || user == nullptr ||
      password == nullptr) {
    return false;
  }
  env->host = host;
  env->port = static_cast<uint16_t>(std::atoi(port));
  env->database = database;
  env->user = user;
  env->password = password;
  return true;
}

MySqlConfig ConfigFor(const MySqlTestEnv& env) {
  MySqlConfig config;
  config.host = env.host;
  config.port = env.port;
  config.database = env.database;
  config.user = env.user;
  config.password = env.password;
  config.connection_type = "pooled";
  config.timeout_ms = 2000;
  config.connect_timeout_ms = 2000;
  config.charset = "utf8mb4_general_ci";
  return config;
}

std::string TableName() {
  static std::atomic<int> counter{0};
  return "imagenote_t6_" + std::to_string(::getpid()) + "_" + std::to_string(counter++);
}

std::string FieldValue(const MySqlResult& result, std::size_t row, std::size_t column) {
  return result.rows.at(row).fields.at(column).value;
}

class TableCleanup {
 public:
  TableCleanup(IMySqlClient* client, std::string table)
      : client_(client), table_(std::move(table)) {
  }
  ~TableCleanup() {
    if (client_ != nullptr) {
      client_->Query("DROP TABLE IF EXISTS " + table_);
    }
  }

 private:
  IMySqlClient* client_;
  std::string table_;
};

class MySqlClientIntegrationTest : public ::testing::Test {
 protected:
  void SetUp() override {
    if (!LoadEnv(&env_)) {
      GTEST_SKIP() << "Set IMAGENOTE_TEST_MYSQL_HOST/PORT/DATABASE/USER/PASSWORD "
                      "(source .deps/mysql-data/test.env)";
    }
    auto created = MySqlClient::Create(ConfigFor(env_), logger_);
    ASSERT_TRUE(created.ok()) << created.error().detail;
    client_ = std::move(created).value();
    ASSERT_TRUE(client_->Ping().ok());
  }

  void CreateTable(const std::string& table) {
    const auto created =
        client_->Query("CREATE TABLE " + table +
                       " (id BIGINT PRIMARY KEY AUTO_INCREMENT, name VARCHAR(128) NOT NULL, "
                       "note VARCHAR(128) NULL, UNIQUE KEY uk_name (name)) ENGINE=InnoDB");
    ASSERT_TRUE(created.ok()) << created.error().detail;
  }

  MySqlTestEnv env_;
  NoopLogger logger_;
  std::unique_ptr<MySqlClient> client_;
};

TEST_F(MySqlClientIntegrationTest, PreparedInsertSelectAndNull) {
  const std::string table = TableName();
  CreateTable(table);
  TableCleanup cleanup(client_.get(), table);

  auto inserted = client_->Execute("INSERT INTO " + table + "(name, note) VALUES (?, ?)",
                                   {std::string("alice"), std::string("hello")});
  ASSERT_TRUE(inserted.ok()) << inserted.error().detail;
  EXPECT_EQ(inserted.value().affected_rows, 1u);
  EXPECT_NE(inserted.value().last_insert_id, 0u);

  auto null_inserted = client_->Execute("INSERT INTO " + table + "(name, note) VALUES (?, ?)",
                                        {std::string("bob"), std::nullptr_t{}});
  ASSERT_TRUE(null_inserted.ok()) << null_inserted.error().detail;

  auto selected = client_->Execute("SELECT name, note FROM " + table + " WHERE name = ?",
                                   {std::string("alice")});
  ASSERT_TRUE(selected.ok()) << selected.error().detail;
  ASSERT_EQ(selected.value().rows.size(), 1u);
  EXPECT_EQ(FieldValue(selected.value(), 0, 0), "alice");
  EXPECT_EQ(FieldValue(selected.value(), 0, 1), "hello");

  auto null_selected =
      client_->Execute("SELECT note FROM " + table + " WHERE name = ?", {std::string("bob")});
  ASSERT_TRUE(null_selected.ok()) << null_selected.error().detail;
  ASSERT_EQ(null_selected.value().rows.size(), 1u);
  ASSERT_EQ(null_selected.value().rows[0].fields.size(), 1u);
  EXPECT_TRUE(null_selected.value().rows[0].fields[0].is_null);
}

TEST_F(MySqlClientIntegrationTest, InjectionPayloadIsStoredAsLiteral) {
  const std::string table = TableName();
  CreateTable(table);
  TableCleanup cleanup(client_.get(), table);

  const std::string payload = "' OR 1=1 --";
  auto inserted = client_->Execute("INSERT INTO " + table + "(name) VALUES (?)", {payload});
  ASSERT_TRUE(inserted.ok()) << inserted.error().detail;

  auto selected = client_->Execute("SELECT name FROM " + table + " WHERE name = ?", {payload});
  ASSERT_TRUE(selected.ok()) << selected.error().detail;
  ASSERT_EQ(selected.value().rows.size(), 1u);
  EXPECT_EQ(FieldValue(selected.value(), 0, 0), payload);

  auto count = client_->Query("SELECT COUNT(*) FROM " + table);
  ASSERT_TRUE(count.ok()) << count.error().detail;
  EXPECT_EQ(FieldValue(count.value(), 0, 0), "1");
}

TEST_F(MySqlClientIntegrationTest, DuplicateKeyMapsToConflict) {
  const std::string table = TableName();
  CreateTable(table);
  TableCleanup cleanup(client_.get(), table);

  const auto first =
      client_->Execute("INSERT INTO " + table + "(name) VALUES (?)", {std::string("a")});
  ASSERT_TRUE(first.ok()) << first.error().detail;

  const auto duplicate =
      client_->Execute("INSERT INTO " + table + "(name) VALUES (?)", {std::string("a")});
  ASSERT_FALSE(duplicate.ok());
  EXPECT_EQ(duplicate.error().code, ErrorCode::kConflict);
}

TEST_F(MySqlClientIntegrationTest, TransactionCommitAndRollback) {
  const std::string table = TableName();
  CreateTable(table);
  TableCleanup cleanup(client_.get(), table);

  auto tx = client_->BeginTransaction(false);
  ASSERT_TRUE(tx.ok()) << tx.error().detail;
  ASSERT_TRUE(tx.value()
                  ->Execute("INSERT INTO " + table + "(name) VALUES (?)", {std::string("commit")})
                  .ok());
  ASSERT_TRUE(tx.value()->Commit().ok());

  auto rollback_tx = client_->BeginTransaction(false);
  ASSERT_TRUE(rollback_tx.ok()) << rollback_tx.error().detail;
  ASSERT_TRUE(rollback_tx.value()
                  ->Execute("INSERT INTO " + table + "(name) VALUES (?)", {std::string("rollback")})
                  .ok());
  ASSERT_TRUE(rollback_tx.value()->Rollback().ok());

  auto count = client_->Query("SELECT COUNT(*) FROM " + table);
  ASSERT_TRUE(count.ok()) << count.error().detail;
  EXPECT_EQ(FieldValue(count.value(), 0, 0), "1");
}

TEST_F(MySqlClientIntegrationTest, ConcurrentPreparedQueries) {
  const std::string table = TableName();
  CreateTable(table);
  TableCleanup cleanup(client_.get(), table);

  constexpr int kThreads = 4;
  constexpr int kPerThread = 10;
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int thread_index = 0; thread_index < kThreads; ++thread_index) {
    threads.emplace_back([&, thread_index]() {
      for (int item = 0; item < kPerThread; ++item) {
        const std::string name = "t" + std::to_string(thread_index) + "_" + std::to_string(item);
        const auto inserted =
            client_->Execute("INSERT INTO " + table + "(name) VALUES (?)", {name});
        if (!inserted.ok()) {
          ++failures;
        }
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }
  EXPECT_EQ(failures.load(), 0);

  auto count = client_->Query("SELECT COUNT(*) FROM " + table);
  ASSERT_TRUE(count.ok()) << count.error().detail;
  EXPECT_EQ(FieldValue(count.value(), 0, 0), std::to_string(kThreads * kPerThread));
}

TEST_F(MySqlClientIntegrationTest, PingFailsClearlyForUnreachableServer) {
  MySqlTestEnv unreachable = env_;
  unreachable.port = 13306;
  MySqlConfig config = ConfigFor(unreachable);
  config.timeout_ms = 300;
  config.connect_timeout_ms = 300;
  auto created = MySqlClient::Create(config, logger_);
  ASSERT_TRUE(created.ok()) << created.error().detail;
  const Status ping = created.value()->Ping();
  EXPECT_FALSE(ping.ok());
  EXPECT_EQ(ping.error().code, ErrorCode::kUnavailable);
}

}  // namespace
}  // namespace imagenote

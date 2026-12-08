#include <gtest/gtest.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "platform/config/app_config.h"
#include "platform/logging/logger.h"
#include "platform/migration/migration_runner.h"
#include "platform/migration/mysql_migration_store.h"
#include "platform/mysql/mysql_client.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"

#ifndef IMAGENOTE_MIGRATIONS_FIXTURE_DIR
#error "IMAGENOTE_MIGRATIONS_FIXTURE_DIR must be defined"
#endif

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

std::string FieldValue(const MySqlResult& result, std::size_t row, std::size_t column) {
  return result.rows.at(row).fields.at(column).value;
}

class MigrationStoreIntegrationTest : public ::testing::Test {
 protected:
  void SetUp() override {
    if (!LoadEnv(&env_)) {
      GTEST_SKIP() << "Set IMAGENOTE_TEST_MYSQL_* (source .deps/mysql-data/test.env)";
    }
    auto created = MySqlClient::Create(ConfigFor(env_), logger_);
    ASSERT_TRUE(created.ok()) << created.error().detail;
    client_ = std::move(created).value();
    ASSERT_TRUE(client_->Ping().ok());
    table_ = "schema_migrations_test_" + std::to_string(::getpid());
    Cleanup();
  }

  void TearDown() override {
    if (client_) {
      Cleanup();
    }
  }

  void Cleanup() {
    client_->Query("DROP TABLE IF EXISTS imagenote_migration_fixture");
    client_->Query("DROP TABLE IF EXISTS " + table_);
  }

  MySqlTestEnv env_;
  NoopLogger logger_;
  std::unique_ptr<MySqlClient> client_;
  std::string table_;
};

TEST_F(MigrationStoreIntegrationTest, AppliesFixturesAndIsIdempotent) {
  MySqlMigrationStore store(*client_, table_);
  MigrationRunner runner(store, logger_);
  const std::filesystem::path fixtures(IMAGENOTE_MIGRATIONS_FIXTURE_DIR);

  const Status first = runner.Up(fixtures);
  ASSERT_TRUE(first.ok()) << first.error().detail;

  auto applied = store.ListApplied();
  ASSERT_TRUE(applied.ok()) << applied.error().detail;
  ASSERT_EQ(applied.value().size(), 2u);
  EXPECT_EQ(applied.value()[0].version, 1u);
  EXPECT_EQ(applied.value()[1].version, 2u);

  auto count = client_->Query("SELECT COUNT(*) FROM imagenote_migration_fixture");
  ASSERT_TRUE(count.ok()) << count.error().detail;
  EXPECT_EQ(FieldValue(count.value(), 0, 0), "1");

  const Status second = runner.Up(fixtures);
  ASSERT_TRUE(second.ok()) << second.error().detail;
  applied = store.ListApplied();
  ASSERT_TRUE(applied.ok());
  EXPECT_EQ(applied.value().size(), 2u);

  const Status report = runner.Report(fixtures);
  EXPECT_TRUE(report.ok()) << report.error().detail;
}

}  // namespace
}  // namespace imagenote

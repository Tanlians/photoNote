#include "platform/config/config_loader.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "platform/config/app_config.h"
#include "shared/error.h"
#include "shared/logging.h"
#include "shared/result.h"
#include "support/temp_dir.h"

namespace imagenote {
namespace {

EnvLookup NoEnv() {
  return [](std::string_view) -> std::optional<std::string> { return std::nullopt; };
}

EnvLookup Env(std::map<std::string, std::string> values) {
  return [values = std::move(values)](std::string_view name) -> std::optional<std::string> {
    const auto it = values.find(std::string(name));
    if (it == values.end()) {
      return std::nullopt;
    }
    return it->second;
  };
}

std::string ValidBase() {
  return "mysql.database=imagenote\nmysql.user=imagenote\n";
}

Result<AppConfig> LoadText(TempDir& dir, std::string_view text, const EnvLookup& env) {
  return ConfigLoader::LoadFromFile(dir.WriteFile("imagenote.conf", text), env);
}

Result<AppConfig> LoadExtra(TempDir& dir, std::string_view extra, const EnvLookup& env = NoEnv()) {
  std::string text = ValidBase();
  text.append(extra);
  return LoadText(dir, text, env);
}

void ExpectInvalid(const Result<AppConfig>& result) {
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kInvalidArgument);
}

std::string ErrorText(const Error& error) {
  return error.message + "\n" + error.detail;
}

void ExpectNoSecret(const Error& error, std::string_view secret) {
  const std::string text = ErrorText(error);
  EXPECT_EQ(text.find(std::string(secret)), std::string::npos)
      << "error text must not contain the password value";
}

TEST(ConfigLoaderTest, AppConfigDefaultsMatchContract) {
  const AppConfig config;

  EXPECT_EQ(config.server.port, 8080);
  EXPECT_EQ(config.server.internal_port, 8081);
  EXPECT_EQ(config.server.num_threads, 0);
  EXPECT_EQ(config.server.max_concurrency, 0);
  EXPECT_EQ(config.server.idle_timeout_sec, 60);
  EXPECT_EQ(config.server.max_body_size, 1u << 20);
  EXPECT_TRUE(config.server.pid_file.empty());
  EXPECT_TRUE(config.server.trusted_proxy_ip.empty());

  EXPECT_EQ(config.mysql.host, "127.0.0.1");
  EXPECT_EQ(config.mysql.port, 3306);
  EXPECT_TRUE(config.mysql.database.empty());
  EXPECT_TRUE(config.mysql.user.empty());
  EXPECT_TRUE(config.mysql.password.empty());
  EXPECT_EQ(config.mysql.connection_type, "pooled");
  EXPECT_EQ(config.mysql.timeout_ms, 1000);
  EXPECT_EQ(config.mysql.connect_timeout_ms, 1000);
  EXPECT_EQ(config.mysql.charset, "utf8mb4_general_ci");

  EXPECT_EQ(config.redis.host, "127.0.0.1");
  EXPECT_EQ(config.redis.port, 6379);
  EXPECT_TRUE(config.redis.password.empty());
  EXPECT_EQ(config.redis.timeout_ms, 200);
  EXPECT_EQ(config.redis.connect_timeout_ms, 500);
  EXPECT_EQ(config.redis.key_prefix, "imagenote:dev:");

  EXPECT_EQ(config.storage.root, std::filesystem::path("./var/uploads"));
  EXPECT_EQ(config.storage.public_base_url, "http://127.0.0.1:8080/uploads");
  EXPECT_EQ(config.storage.max_object_bytes, 10u * 1024u * 1024u);
  EXPECT_EQ(config.storage.worker_threads, 2u);
  EXPECT_EQ(config.storage.queue_capacity, 64u);

  EXPECT_EQ(config.maintenance.interval_seconds, 900);
  EXPECT_EQ(config.maintenance.orphan_media_age_seconds, 86400u);
  EXPECT_EQ(config.maintenance.batch_size, 100u);

  EXPECT_EQ(config.log.level, LogLevel::kInfo);
  EXPECT_EQ(config.log.sink, "stderr");
}

TEST(ConfigLoaderTest, LoadsMinimalConfigAndKeepsDefaults) {
  TempDir dir;
  const auto result = LoadText(dir, ValidBase(), NoEnv());
  ASSERT_TRUE(result.ok()) << result.error().detail;
  const AppConfig& config = result.value();

  EXPECT_EQ(config.server.port, 8080);
  EXPECT_EQ(config.server.internal_port, 8081);
  EXPECT_EQ(config.mysql.database, "imagenote");
  EXPECT_EQ(config.mysql.user, "imagenote");
  EXPECT_TRUE(config.mysql.password.empty());
  EXPECT_EQ(config.mysql.port, 3306);
  EXPECT_EQ(config.redis.port, 6379);
  EXPECT_EQ(config.storage.worker_threads, 2u);
  EXPECT_EQ(config.log.level, LogLevel::kInfo);
  EXPECT_EQ(config.log.sink, "stderr");
}

TEST(ConfigLoaderTest, LoadsExampleConfig) {
#ifdef IMAGENOTE_CONFIG_EXAMPLE_PATH
  const auto result = ConfigLoader::LoadFromFile(IMAGENOTE_CONFIG_EXAMPLE_PATH, NoEnv());
  ASSERT_TRUE(result.ok()) << result.error().detail;
  EXPECT_EQ(result.value().mysql.port, 3307);
  EXPECT_EQ(result.value().redis.port, 6379);
#else
  GTEST_SKIP() << "IMAGENOTE_CONFIG_EXAMPLE_PATH is not defined";
#endif
}

TEST(ConfigLoaderTest, ParsesEveryKeyAndAppliesMysqlPasswordFromEnv) {
  TempDir dir;
  const std::string text = ValidBase() +
                           "server.port=9090\n"
                           "server.internal_port=9091\n"
                           "server.num_threads=8\n"
                           "server.max_concurrency=4096\n"
                           "server.idle_timeout_sec=120\n"
                           "server.max_body_size=2048\n"
                           "server.pid_file=/tmp/imagenote.pid\n"
                           "server.trusted_proxy_ip=127.0.0.1\n"
                           "mysql.host=db.local\n"
                           "mysql.port=3307\n"
                           "mysql.connection_type=pooled\n"
                           "mysql.timeout_ms=1500\n"
                           "mysql.connect_timeout_ms=2000\n"
                           "mysql.charset=utf8mb4_bin\n"
                           "redis.host=cache.local\n"
                           "redis.port=6380\n"
                           "redis.timeout_ms=250\n"
                           "redis.connect_timeout_ms=600\n"
                           "redis.key_prefix=imagenote:test:\n"
                           "storage.root=/tmp/imagenote-uploads\n"
                           "storage.public_base_url=https://cdn.example.com/uploads\n"
                           "storage.max_object_bytes=1048576\n"
                           "storage.worker_threads=4\n"
                           "storage.queue_capacity=128\n"
                           "maintenance.interval_seconds=60\n"
                           "maintenance.orphan_media_age_seconds=3600\n"
                           "maintenance.batch_size=25\n"
                           "log.level=debug\n"
                           "log.sink=stderr\n";

  const auto result = LoadText(dir, text, Env({{"IMAGENOTE_MYSQL_PASSWORD", "env-secret"}}));
  ASSERT_TRUE(result.ok()) << result.error().detail;
  const AppConfig& config = result.value();

  EXPECT_EQ(config.server.port, 9090);
  EXPECT_EQ(config.server.internal_port, 9091);
  EXPECT_EQ(config.server.num_threads, 8);
  EXPECT_EQ(config.server.max_concurrency, 4096);
  EXPECT_EQ(config.server.idle_timeout_sec, 120);
  EXPECT_EQ(config.server.max_body_size, 2048u);
  EXPECT_EQ(config.server.pid_file, "/tmp/imagenote.pid");
  EXPECT_EQ(config.server.trusted_proxy_ip, "127.0.0.1");

  EXPECT_EQ(config.mysql.host, "db.local");
  EXPECT_EQ(config.mysql.port, 3307);
  EXPECT_EQ(config.mysql.database, "imagenote");
  EXPECT_EQ(config.mysql.user, "imagenote");
  EXPECT_EQ(config.mysql.password, "env-secret");
  EXPECT_EQ(config.mysql.connection_type, "pooled");
  EXPECT_EQ(config.mysql.timeout_ms, 1500);
  EXPECT_EQ(config.mysql.connect_timeout_ms, 2000);
  EXPECT_EQ(config.mysql.charset, "utf8mb4_bin");

  EXPECT_EQ(config.redis.host, "cache.local");
  EXPECT_EQ(config.redis.port, 6380);
  EXPECT_TRUE(config.redis.password.empty());
  EXPECT_EQ(config.redis.timeout_ms, 250);
  EXPECT_EQ(config.redis.connect_timeout_ms, 600);
  EXPECT_EQ(config.redis.key_prefix, "imagenote:test:");

  EXPECT_EQ(config.storage.root, std::filesystem::path("/tmp/imagenote-uploads"));
  EXPECT_EQ(config.storage.public_base_url, "https://cdn.example.com/uploads");
  EXPECT_EQ(config.storage.max_object_bytes, 1048576u);
  EXPECT_EQ(config.storage.worker_threads, 4u);
  EXPECT_EQ(config.storage.queue_capacity, 128u);

  EXPECT_EQ(config.maintenance.interval_seconds, 60);
  EXPECT_EQ(config.maintenance.orphan_media_age_seconds, 3600u);
  EXPECT_EQ(config.maintenance.batch_size, 25u);

  EXPECT_EQ(config.log.level, LogLevel::kDebug);
  EXPECT_EQ(config.log.sink, "stderr");
}

TEST(ConfigLoaderTest, TrimsWhitespaceAndIgnoresCommentsAndBlankLines) {
  TempDir dir;
  const std::string text =
      "# top-level comment\n"
      "\n"
      "   \t  \n"
      "  server.port = 9090 \t\n"
      "mysql.database =imagenote\n"
      "\tmysql.user\t=\timagenote\t\n"
      "   # indented comment\n";

  const auto result = LoadText(dir, text, NoEnv());
  ASSERT_TRUE(result.ok()) << result.error().detail;
  EXPECT_EQ(result.value().server.port, 9090);
  EXPECT_EQ(result.value().mysql.database, "imagenote");
  EXPECT_EQ(result.value().mysql.user, "imagenote");
}

TEST(ConfigLoaderTest, RejectsMissingFile) {
  TempDir dir;
  const auto result = ConfigLoader::LoadFromFile(dir.File("does-not-exist.conf"), NoEnv());
  ExpectInvalid(result);
}

TEST(ConfigLoaderTest, RejectsMalformedLines) {
  TempDir dir;
  const std::string cases[] = {
      ValidBase() + "server.port 9090\n",
      ValidBase() + "=9090\n",
  };
  for (const std::string& text : cases) {
    const auto result = LoadText(dir, text, NoEnv());
    ExpectInvalid(result);
  }
}

TEST(ConfigLoaderTest, RejectsInvalidMaintenanceSettings) {
  TempDir dir;
  ExpectInvalid(LoadExtra(dir, "maintenance.interval_seconds=30\n"));
  ExpectInvalid(LoadExtra(dir, "maintenance.orphan_media_age_seconds=10\n"));
  ExpectInvalid(LoadExtra(dir, "maintenance.batch_size=0\n"));
}

TEST(ConfigLoaderTest, RejectsDuplicateKeys) {
  TempDir dir;
  const auto result = LoadExtra(dir, "mysql.user=other\n");
  ExpectInvalid(result);
}

TEST(ConfigLoaderTest, RejectsUnknownKeys) {
  TempDir dir;
  const auto result = LoadExtra(dir, "server.prot=9090\n");
  ExpectInvalid(result);
}

TEST(ConfigLoaderTest, RejectsMysqlPasswordInFileWithoutLeakingIt) {
  TempDir dir;
  const std::string secret = "mysql-s3cr3t-value";
  const auto result = LoadText(dir, ValidBase() + "mysql.password=" + secret + "\n", NoEnv());
  ExpectInvalid(result);
  ExpectNoSecret(result.error(), secret);
  EXPECT_NE(ErrorText(result.error()).find("IMAGENOTE_MYSQL_PASSWORD"), std::string::npos);
}

TEST(ConfigLoaderTest, RejectsRedisPasswordInFileWithoutLeakingIt) {
  TempDir dir;
  const std::string secret = "redis-s3cr3t-value";
  const auto result = LoadText(dir, ValidBase() + "redis.password=" + secret + "\n", NoEnv());
  ExpectInvalid(result);
  ExpectNoSecret(result.error(), secret);
  EXPECT_NE(ErrorText(result.error()).find("IMAGENOTE_REDIS_PASSWORD"), std::string::npos);
}

TEST(ConfigLoaderTest, RejectsRedisPasswordFromEnvWithoutLeakingIt) {
  TempDir dir;
  const std::string secret = "redis-env-s3cr3t";
  const auto result = LoadText(dir, ValidBase(), Env({{"IMAGENOTE_REDIS_PASSWORD", secret}}));
  ExpectInvalid(result);
  ExpectNoSecret(result.error(), secret);
  EXPECT_NE(ErrorText(result.error()).find("AUTH"), std::string::npos);
}

TEST(ConfigLoaderTest, RejectsInvalidServerValues) {
  struct Case {
    const char* line;
    const char* label;
  };
  const Case cases[] = {
      {"server.port=0\n", "port zero"},
      {"server.port=65536\n", "port too large"},
      {"server.port=not-a-number\n", "port not numeric"},
      {"server.internal_port=0\n", "internal port zero"},
      {"server.internal_port=65536\n", "internal port too large"},
      {"server.internal_port=8080\n", "internal port equals public port"},
      {"server.num_threads=-1\n", "negative threads"},
      {"server.num_threads=1025\n", "too many threads"},
      {"server.max_concurrency=-1\n", "negative concurrency"},
      {"server.max_concurrency=100001\n", "concurrency too large"},
      {"server.idle_timeout_sec=0\n", "idle timeout zero"},
      {"server.idle_timeout_sec=86401\n", "idle timeout too large"},
      {"server.max_body_size=1023\n", "body size too small"},
      {"server.max_body_size=67108865\n", "body size too large"},
  };

  for (const Case& test_case : cases) {
    SCOPED_TRACE(test_case.label);
    TempDir dir;
    ExpectInvalid(LoadExtra(dir, test_case.line));
  }
}

TEST(ConfigLoaderTest, RejectsInvalidMysqlValues) {
  struct Case {
    const char* line;
    const char* label;
  };
  const Case cases[] = {
      {"mysql.host=\n", "empty host"},
      {"mysql.port=0\n", "port zero"},
      {"mysql.port=65536\n", "port too large"},
      {"mysql.timeout_ms=0\n", "timeout zero"},
      {"mysql.timeout_ms=30001\n", "timeout too large"},
      {"mysql.connect_timeout_ms=0\n", "connect timeout zero"},
      {"mysql.connect_timeout_ms=30001\n", "connect timeout too large"},
      {"mysql.charset=\n", "empty charset"},
      {"mysql.connection_type=single\n", "single unsupported"},
      {"mysql.connection_type=other\n", "unknown connection type"},
  };

  for (const Case& test_case : cases) {
    SCOPED_TRACE(test_case.label);
    TempDir dir;
    ExpectInvalid(LoadExtra(dir, test_case.line));
  }
}

TEST(ConfigLoaderTest, RejectsInvalidRedisValues) {
  struct Case {
    const char* line;
    const char* label;
  };
  const Case cases[] = {
      {"redis.host=\n", "empty host"},
      {"redis.port=0\n", "port zero"},
      {"redis.port=65536\n", "port too large"},
      {"redis.timeout_ms=0\n", "timeout zero"},
      {"redis.timeout_ms=5001\n", "timeout too large"},
      {"redis.connect_timeout_ms=0\n", "connect timeout zero"},
      {"redis.connect_timeout_ms=5001\n", "connect timeout too large"},
      {"redis.key_prefix=\n", "empty key prefix"},
      {"redis.key_prefix=with space\n", "space in key prefix"},
      {"redis.key_prefix=with\ttab\n", "tab in key prefix"},
  };

  for (const Case& test_case : cases) {
    SCOPED_TRACE(test_case.label);
    TempDir dir;
    ExpectInvalid(LoadExtra(dir, test_case.line));
  }

  TempDir dir;
  ExpectInvalid(LoadExtra(dir, "redis.key_prefix=" + std::string(65, 'a') + "\n"));
}

TEST(ConfigLoaderTest, RejectsInvalidStorageAndLogValues) {
  struct Case {
    const char* line;
    const char* label;
  };
  const Case cases[] = {
      {"storage.root=\n", "empty root"},
      {"storage.public_base_url=ftp://example.com/uploads\n", "bad scheme"},
      {"storage.public_base_url=127.0.0.1:8080/uploads\n", "missing scheme"},
      {"storage.max_object_bytes=0\n", "object size zero"},
      {"storage.max_object_bytes=104857601\n", "object size too large"},
      {"storage.worker_threads=0\n", "zero workers"},
      {"storage.worker_threads=9\n", "too many workers"},
      {"storage.queue_capacity=0\n", "zero queue"},
      {"storage.queue_capacity=4097\n", "queue too large"},
      {"log.level=trace\n", "unknown log level"},
      {"log.sink=stdout\n", "unsupported sink"},
  };

  for (const Case& test_case : cases) {
    SCOPED_TRACE(test_case.label);
    TempDir dir;
    ExpectInvalid(LoadExtra(dir, test_case.line));
  }
}

TEST(ConfigLoaderTest, RejectsEmptyDatabaseAndUser) {
  TempDir dir;
  ExpectInvalid(LoadText(dir, "mysql.database=\nmysql.user=imagenote\n", NoEnv()));
  ExpectInvalid(LoadText(dir, "mysql.database=imagenote\nmysql.user=\n", NoEnv()));
}

TEST(ConfigLoaderTest, RejectsSingleConnectionTypeWithClearMessage) {
  TempDir dir;
  const auto result = LoadExtra(dir, "mysql.connection_type=single\n");
  ExpectInvalid(result);
  EXPECT_NE(ErrorText(result.error()).find("pooled"), std::string::npos);
}

TEST(ConfigLoaderTest, AcceptsBoundaryValues) {
  TempDir dir;
  const std::string text = ValidBase() +
                           "server.port=1\n"
                           "server.internal_port=-1\n"
                           "server.num_threads=1024\n"
                           "server.max_concurrency=100000\n"
                           "server.idle_timeout_sec=86400\n"
                           "server.max_body_size=67108864\n"
                           "mysql.port=65535\n"
                           "mysql.timeout_ms=30000\n"
                           "mysql.connect_timeout_ms=30000\n"
                           "redis.port=1\n"
                           "redis.timeout_ms=5000\n"
                           "redis.connect_timeout_ms=5000\n"
                           "redis.key_prefix=" +
                           std::string(64, 'a') +
                           "\n"
                           "storage.public_base_url=http://127.0.0.1:8080/uploads\n"
                           "storage.max_object_bytes=104857600\n"
                           "storage.worker_threads=8\n"
                           "storage.queue_capacity=4096\n"
                           "log.level=error\n";

  const auto result = LoadText(dir, text, NoEnv());
  ASSERT_TRUE(result.ok()) << result.error().detail;
  EXPECT_EQ(result.value().server.max_body_size, 67108864u);
  EXPECT_EQ(result.value().storage.max_object_bytes, 104857600u);
}

TEST(ConfigLoaderTest, AcceptsDisabledInternalPort) {
  TempDir dir;
  const auto result = LoadExtra(dir, "server.internal_port=-1\n");
  ASSERT_TRUE(result.ok()) << result.error().detail;
  EXPECT_EQ(result.value().server.internal_port, -1);
}

TEST(ConfigLoaderTest, AcceptsEachLogLevel) {
  const std::pair<const char*, LogLevel> levels[] = {
      {"debug", LogLevel::kDebug},
      {"info", LogLevel::kInfo},
      {"warn", LogLevel::kWarn},
      {"error", LogLevel::kError},
  };
  for (const auto& entry : levels) {
    SCOPED_TRACE(entry.first);
    TempDir dir;
    const auto result = LoadExtra(dir, std::string("log.level=") + entry.first + "\n");
    ASSERT_TRUE(result.ok()) << result.error().detail;
    EXPECT_EQ(result.value().log.level, entry.second);
  }
}

}  // namespace
}  // namespace imagenote

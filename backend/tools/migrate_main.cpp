#include <gflags/gflags.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "platform/config/app_config.h"
#include "platform/config/config_loader.h"
#include "platform/logging/logger.h"
#include "platform/migration/migration_runner.h"
#include "platform/migration/mysql_migration_store.h"
#include "platform/mysql/mysql_client.h"
#include "platform/time/system_clock.h"
#include "shared/error.h"
#include "shared/result.h"

DEFINE_string(config, "config/imagenote.conf", "Path to the key=value configuration file");
DEFINE_string(migrations_dir, "migrations", "Directory containing NNNN_name.up.sql files");
DEFINE_string(command, "status", "Migration command: up or status");

namespace {

std::optional<std::string> LookupEnv(std::string_view name) {
  const std::string key(name);
  const char* value = std::getenv(key.c_str());
  if (value == nullptr) {
    return std::nullopt;
  }
  return std::string(value);
}

int Fail(const std::string& message) {
  std::fprintf(stderr, "%s\n", message.c_str());
  return 1;
}

}  // namespace

int main(int argc, char* argv[]) {
  GFLAGS_NAMESPACE::ParseCommandLineFlags(&argc, &argv, true);

  auto config =
      imagenote::ConfigLoader::LoadFromFile(std::filesystem::path(FLAGS_config), LookupEnv);
  if (!config.ok()) {
    return Fail(config.error().message + ": " + config.error().detail);
  }

  imagenote::StderrSink sink;
  imagenote::SystemClock clock;
  imagenote::StructuredLogger logger(config.value().log.level, sink, clock);

  auto client = imagenote::MySqlClient::Create(config.value().mysql, logger);
  if (!client.ok()) {
    return Fail(client.error().message + ": " + client.error().detail);
  }

  imagenote::MySqlMigrationStore store(*client.value());
  imagenote::MigrationRunner runner(store, logger);

  imagenote::Status result = imagenote::Status::Err(
      imagenote::Error{imagenote::ErrorCode::kInvalidArgument, "unknown migration command",
                       "expected up or status", ""});
  if (FLAGS_command == "up") {
    result = runner.Up(std::filesystem::path(FLAGS_migrations_dir));
  } else if (FLAGS_command == "status") {
    result = runner.Report(std::filesystem::path(FLAGS_migrations_dir));
  }

  if (!result.ok()) {
    return Fail(result.error().message + ": " + result.error().detail);
  }
  return 0;
}

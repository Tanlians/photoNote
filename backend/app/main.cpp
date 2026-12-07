#include <gflags/gflags.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "app/application.h"
#include "modules/identity/config/identity_config.h"
#include "platform/config/app_config.h"
#include "platform/config/config_loader.h"
#include "platform/logging/logger.h"
#include "platform/time/system_clock.h"
#include "shared/error.h"
#include "shared/result.h"

DEFINE_string(config, "config/imagenote.conf", "Path to the key=value configuration file");
DEFINE_string(identity_config, "config/identity.conf",
              "Path to the optional Identity key=value configuration file");
DEFINE_bool(show_version, false, "Print the ImageNote version and exit");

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

  if (FLAGS_show_version) {
    std::printf("imagenote 0.1.0\n");
    return 0;
  }

  auto config =
      imagenote::ConfigLoader::LoadFromFile(std::filesystem::path(FLAGS_config), LookupEnv);
  if (!config.ok()) {
    return Fail(config.error().message + ": " + config.error().detail);
  }

  imagenote::StderrSink sink;
  imagenote::SystemClock clock;
  imagenote::StructuredLogger logger(config.value().log.level, sink, clock);

  imagenote::identity::IdentityConfig identity_config;
  const std::filesystem::path identity_path(FLAGS_identity_config);
  std::error_code identity_error;
  if (std::filesystem::exists(identity_path, identity_error)) {
    auto loaded = imagenote::identity::LoadIdentityConfig(identity_path);
    if (!loaded.ok()) {
      return Fail(loaded.error().message + ": " + loaded.error().detail);
    }
    identity_config = loaded.value();
  } else if (identity_error) {
    return Fail("cannot inspect identity config: " + identity_error.message());
  } else {
    logger.Log(imagenote::LogLevel::kWarn, "identity_config_defaults",
               {{"path", identity_path.string()}});
  }

  auto application = imagenote::Application::Create(config.value(), identity_config, logger);
  if (!application.ok()) {
    return Fail(application.error().message + ": " + application.error().detail);
  }

  const imagenote::Status started = application.value()->Start();
  if (!started.ok()) {
    return Fail(started.error().message + ": " + started.error().detail);
  }

  logger.Log(imagenote::LogLevel::kInfo, "server_started",
             {{"port", std::to_string(config.value().server.port)},
              {"internal_port", std::to_string(config.value().server.internal_port)}});

  const int result = application.value()->Run();
  application.value()->Stop();
  logger.Log(imagenote::LogLevel::kInfo, "server_stopped");
  return result;
}

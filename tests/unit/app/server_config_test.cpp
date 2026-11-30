#include "app/server_config.h"

#include <brpc/protocol.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include "platform/config/app_config.h"

namespace imagenote {
namespace {

TEST(ServerConfigTest, MapsAllFieldsAndBodyLimit) {
  ServerConfig config;
  config.port = 9090;
  config.internal_port = 9091;
  config.num_threads = 8;
  config.max_concurrency = 4096;
  config.idle_timeout_sec = 120;
  config.max_body_size = 2048;
  config.pid_file = "/tmp/imagenote-test.pid";

  const uint64_t previous_limit = brpc::FLAGS_max_body_size;
  brpc::ServerOptions options;
  ConfigureServerOptions(config, nullptr, &options);

  EXPECT_EQ(options.http_master_service, nullptr);
  EXPECT_EQ(options.internal_port, 9091);
  EXPECT_EQ(options.num_threads, 8);
  EXPECT_EQ(options.max_concurrency, 4096);
  EXPECT_EQ(options.idle_timeout_sec, 120);
  EXPECT_EQ(options.pid_file, "/tmp/imagenote-test.pid");
  EXPECT_TRUE(options.has_builtin_services);
  EXPECT_EQ(brpc::FLAGS_max_body_size, 2048u);

  brpc::FLAGS_max_body_size = previous_limit;
}

TEST(ServerConfigTest, AllowsDisabledInternalPortAndUnlimitedConcurrency) {
  ServerConfig config;
  config.internal_port = -1;
  config.max_concurrency = 0;
  config.max_body_size = 1 << 20;

  const uint64_t previous_limit = brpc::FLAGS_max_body_size;
  brpc::ServerOptions options;
  ConfigureServerOptions(config, nullptr, &options);

  EXPECT_EQ(options.internal_port, -1);
  EXPECT_EQ(options.max_concurrency, 0);
  EXPECT_EQ(brpc::FLAGS_max_body_size, static_cast<uint64_t>(1 << 20));
  brpc::FLAGS_max_body_size = previous_limit;
}

}  // namespace
}  // namespace imagenote

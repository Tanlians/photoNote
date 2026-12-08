#ifndef IMAGENOTE_PLATFORM_CONFIG_APP_CONFIG_H_
#define IMAGENOTE_PLATFORM_CONFIG_APP_CONFIG_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include "shared/logging.h"

namespace imagenote {

struct ServerConfig {
  uint16_t port = 8080;
  int internal_port = 8081;  // -1 disables the brpc built-in service.
  int num_threads = 0;       // 0 lets brpc choose.
  int max_concurrency = 0;   // 0 means unlimited.
  int idle_timeout_sec = 60;
  uint64_t max_body_size = 1 << 20;
  std::string pid_file;
  // Empty disables X-Real-IP trust. Set to the proxy's source IP (127.0.0.1
  // for same-host Nginx) to preserve the real client IP in logs/rate limits.
  std::string trusted_proxy_ip;
};

struct MySqlConfig {
  std::string host = "127.0.0.1";
  uint16_t port = 3306;
  std::string database;
  std::string user;
  // Loaded only from IMAGENOTE_MYSQL_PASSWORD, never from the config file.
  std::string password;
  std::string connection_type = "pooled";
  int timeout_ms = 1000;
  int connect_timeout_ms = 1000;
  std::string charset = "utf8mb4_general_ci";
};

struct RedisConfig {
  std::string host = "127.0.0.1";
  uint16_t port = 6379;
  // Loaded only from IMAGENOTE_REDIS_PASSWORD and must stay empty in Phase 1.
  std::string password;
  int timeout_ms = 200;
  int connect_timeout_ms = 500;
  std::string key_prefix = "imagenote:dev:";
};

struct StorageConfig {
  std::filesystem::path root = "./var/uploads";
  std::string public_base_url = "http://127.0.0.1:8080/uploads";
  uint64_t max_object_bytes = 10 * 1024 * 1024;
  size_t worker_threads = 2;
  size_t queue_capacity = 64;
};

struct MaintenanceConfig {
  // 0 disables the background maintenance thread.
  int interval_seconds = 900;
  uint64_t orphan_media_age_seconds = 24 * 3600;
  size_t batch_size = 100;
};

struct LogConfig {
  LogLevel level = LogLevel::kInfo;
  std::string sink = "stderr";
};

struct AppConfig {
  ServerConfig server;
  MySqlConfig mysql;
  RedisConfig redis;
  StorageConfig storage;
  MaintenanceConfig maintenance;
  LogConfig log;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_CONFIG_APP_CONFIG_H_

add_library(imagenote_platform STATIC
  config/config_loader.cpp
  config/key_value_file.cpp
  executor/task_executor.cpp
  logging/logger.cpp
  logging/redaction.cpp
  time/system_clock.cpp
  crypto/openssl_random.cpp
  crypto/sha256.cpp
  mysql/mysql_client.cpp
  mysql/mysql_error_mapper.cpp
  migration/migration_scanner.cpp
  migration/migration_runner.cpp
  migration/mysql_migration_store.cpp
  redis/redis_cache.cpp
  storage/posix_file_system.cpp
  storage/local_file_storage.cpp
  storage/object_storage_sync.cpp)

# Consumers include "platform/config/app_config.h", "platform/logging/logger.h",
# and so on, with backend/ as the include root.
target_include_directories(imagenote_platform
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_link_libraries(imagenote_platform
  PUBLIC
    imagenote_shared
  PRIVATE
    OpenSSL::Crypto
    Threads::Threads
    brpc::brpc)

imagenote_enable_warnings(imagenote_platform)

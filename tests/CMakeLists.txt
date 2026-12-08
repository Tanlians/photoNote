# Build a unit-test executable from the supplied sources, link it against the
# shared contracts and GoogleTest, and register it with CTest under the "unit"
# label. The tests/ directory is on the include path so tests can use
# "support/fake_random.h" and similar helpers.
function(imagenote_add_unit_test name)
  add_executable("${name}" ${ARGN})
  target_link_libraries("${name}"
    PRIVATE
      imagenote_shared
      GTest::gtest_main
      GTest::gtest
      Threads::Threads)
  target_include_directories("${name}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  imagenote_enable_warnings("${name}")

  add_test(NAME "${name}" COMMAND "${name}")
  set_tests_properties("${name}" PROPERTIES LABELS "unit")
endfunction()

function(imagenote_add_integration_test name)
  add_executable("${name}" ${ARGN})
  target_link_libraries("${name}"
    PRIVATE
      imagenote_platform
      GTest::gtest_main
      GTest::gtest
      Threads::Threads)
  target_include_directories("${name}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  imagenote_enable_warnings("${name}")

  add_test(NAME "${name}" COMMAND "${name}")
  set_tests_properties("${name}" PROPERTIES LABELS "integration")
endfunction()

add_executable(build_smoke_test unit/smoke/build_smoke_test.cpp)
target_link_libraries(build_smoke_test
  PRIVATE
    GTest::gtest_main
    GTest::gtest
    Threads::Threads)
imagenote_enable_warnings(build_smoke_test)

add_test(NAME build_smoke_test COMMAND build_smoke_test)
set_tests_properties(build_smoke_test PROPERTIES LABELS "unit")

imagenote_add_unit_test(result_test unit/shared/result_test.cpp)
imagenote_add_unit_test(object_key_test unit/shared/object_key_test.cpp)
imagenote_add_unit_test(request_id_test unit/shared/request_id_test.cpp)

imagenote_add_unit_test(config_loader_test unit/config/config_loader_test.cpp)
target_link_libraries(config_loader_test PRIVATE imagenote_platform)
target_compile_definitions(config_loader_test
  PRIVATE
    IMAGENOTE_CONFIG_EXAMPLE_PATH="${CMAKE_SOURCE_DIR}/config/imagenote.conf.example")

imagenote_add_unit_test(logger_test unit/logging/logger_test.cpp)
target_link_libraries(logger_test PRIVATE imagenote_platform)

imagenote_add_unit_test(platform_primitives_test unit/platform/primitives_test.cpp)
target_link_libraries(platform_primitives_test PRIVATE imagenote_platform)

imagenote_add_unit_test(router_test unit/delivery/router_test.cpp)
target_link_libraries(router_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(http_status_test unit/delivery/http_status_test.cpp)
target_link_libraries(http_status_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(json_response_test unit/delivery/json_response_test.cpp)
target_link_libraries(json_response_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(json_reader_test unit/delivery/json_reader_test.cpp)
target_link_libraries(json_reader_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(multipart_test unit/delivery/multipart_test.cpp)
target_link_libraries(multipart_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(query_string_test unit/delivery/query_string_test.cpp)
target_link_libraries(query_string_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(gateway_core_test unit/delivery/gateway_core_test.cpp)
target_link_libraries(gateway_core_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(client_ip_test unit/delivery/client_ip_test.cpp)
target_link_libraries(client_ip_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(health_handler_test unit/delivery/health_handler_test.cpp)
target_link_libraries(health_handler_test PRIVATE imagenote_delivery_http)

imagenote_add_unit_test(mysql_error_mapper_test unit/mysql/mysql_error_mapper_test.cpp)
target_link_libraries(mysql_error_mapper_test PRIVATE imagenote_platform)

imagenote_add_integration_test(mysql_client_integration_test
  integration/mysql/mysql_client_integration_test.cpp)
set_tests_properties(mysql_client_integration_test PROPERTIES LABELS "integration;mysql")

imagenote_add_unit_test(migration_scanner_test unit/migration/migration_scanner_test.cpp)
target_link_libraries(migration_scanner_test PRIVATE imagenote_platform)

imagenote_add_unit_test(migration_runner_test unit/migration/migration_runner_test.cpp)
target_link_libraries(migration_runner_test PRIVATE imagenote_platform)

imagenote_add_integration_test(migration_store_integration_test
  integration/mysql/migration_store_integration_test.cpp)
target_compile_definitions(migration_store_integration_test
  PRIVATE
    IMAGENOTE_MIGRATIONS_FIXTURE_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/migrations")
set_tests_properties(migration_store_integration_test PROPERTIES LABELS "integration;mysql")

imagenote_add_unit_test(redis_key_test unit/redis/redis_key_test.cpp)
target_link_libraries(redis_key_test PRIVATE imagenote_platform)

imagenote_add_integration_test(redis_cache_integration_test
  integration/redis/redis_cache_integration_test.cpp)
set_tests_properties(redis_cache_integration_test PROPERTIES LABELS "integration;redis")

imagenote_add_unit_test(local_file_storage_test unit/storage/local_file_storage_test.cpp)
target_link_libraries(local_file_storage_test PRIVATE imagenote_platform)

imagenote_add_unit_test(server_config_test unit/app/server_config_test.cpp)
target_link_libraries(server_config_test PRIVATE imagenote_app)

imagenote_add_unit_test(task_executor_test unit/executor/task_executor_test.cpp)
target_link_libraries(task_executor_test PRIVATE imagenote_platform)

imagenote_add_unit_test(identity_domain_test unit/identity/identity_domain_test.cpp)
target_link_libraries(identity_domain_test PRIVATE imagenote_identity_domain)

imagenote_add_unit_test(identity_application_test unit/identity/identity_application_test.cpp)
target_link_libraries(identity_application_test PRIVATE imagenote_identity_application)

imagenote_add_unit_test(identity_infrastructure_test unit/identity/identity_infrastructure_test.cpp)
target_link_libraries(identity_infrastructure_test
  PRIVATE
    imagenote_identity_config
    imagenote_identity_infrastructure
    imagenote_platform)

imagenote_add_integration_test(identity_repository_integration_test
  integration/mysql/identity_repository_integration_test.cpp)
target_link_libraries(identity_repository_integration_test
  PRIVATE
    imagenote_identity_infrastructure
    imagenote_platform)
target_compile_definitions(identity_repository_integration_test
  PRIVATE
    IMAGENOTE_MIGRATIONS_DIR="${CMAKE_SOURCE_DIR}/migrations")
set_tests_properties(identity_repository_integration_test
  PROPERTIES LABELS "integration;mysql")

imagenote_add_unit_test(media_domain_test unit/media/media_domain_test.cpp)
target_link_libraries(media_domain_test PRIVATE imagenote_media_domain)

imagenote_add_unit_test(media_application_test unit/media/media_application_test.cpp)
target_link_libraries(media_application_test PRIVATE imagenote_media_application)

imagenote_add_unit_test(note_domain_test unit/note/note_domain_test.cpp)
target_link_libraries(note_domain_test PRIVATE imagenote_note_domain)

imagenote_add_unit_test(note_application_test unit/note/note_application_test.cpp)
target_link_libraries(note_application_test PRIVATE imagenote_note_application)

imagenote_add_unit_test(interaction_domain_test unit/interaction/interaction_domain_test.cpp)
target_link_libraries(interaction_domain_test PRIVATE imagenote_interaction_domain)

imagenote_add_unit_test(interaction_application_test
  unit/interaction/interaction_application_test.cpp)
target_link_libraries(interaction_application_test PRIVATE imagenote_interaction_application)

imagenote_add_integration_test(media_repository_integration_test
  integration/mysql/media_repository_integration_test.cpp)
target_link_libraries(media_repository_integration_test
  PRIVATE
    imagenote_media_infrastructure
    imagenote_platform)
target_compile_definitions(media_repository_integration_test
  PRIVATE
    IMAGENOTE_MIGRATIONS_DIR="${CMAKE_SOURCE_DIR}/migrations")
set_tests_properties(media_repository_integration_test
  PROPERTIES LABELS "integration;mysql")

imagenote_add_integration_test(note_repository_integration_test
  integration/mysql/note_repository_integration_test.cpp)
target_link_libraries(note_repository_integration_test
  PRIVATE
    imagenote_media_infrastructure
    imagenote_note_infrastructure
    imagenote_platform)
target_compile_definitions(note_repository_integration_test
  PRIVATE
    IMAGENOTE_MIGRATIONS_DIR="${CMAKE_SOURCE_DIR}/migrations")
set_tests_properties(note_repository_integration_test
  PROPERTIES LABELS "integration;mysql")

imagenote_add_integration_test(interaction_repository_integration_test
  integration/mysql/interaction_repository_integration_test.cpp)
target_link_libraries(interaction_repository_integration_test
  PRIVATE
    imagenote_interaction_infrastructure
    imagenote_platform)
target_compile_definitions(interaction_repository_integration_test
  PRIVATE
    IMAGENOTE_MIGRATIONS_DIR="${CMAKE_SOURCE_DIR}/migrations")
set_tests_properties(interaction_repository_integration_test
  PROPERTIES LABELS "integration;mysql")

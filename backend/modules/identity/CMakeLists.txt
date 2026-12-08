add_library(imagenote_identity_domain STATIC
  domain/profile.cpp
  domain/user.cpp
  domain/user_session.cpp)

target_include_directories(imagenote_identity_domain
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_identity_domain
  PUBLIC
    imagenote_shared)

imagenote_enable_warnings(imagenote_identity_domain)

add_library(imagenote_identity_application STATIC
  application/authenticate_session.cpp
  application/cleanup_expired_sessions.cpp
  application/get_current_user.cpp
  application/get_user.cpp
  application/login_user.cpp
  application/logout_user.cpp
  application/register_user.cpp
  application/update_profile.cpp)

target_include_directories(imagenote_identity_application
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_identity_application
  PUBLIC
    imagenote_identity_domain
    imagenote_shared)

imagenote_enable_warnings(imagenote_identity_application)

add_library(imagenote_identity_infrastructure STATIC
  infrastructure/base64url.cpp
  infrastructure/cache_login_rate_limiter.cpp
  infrastructure/mysql_mapping.cpp
  infrastructure/mysql_session_repository.cpp
  infrastructure/mysql_user_repository.cpp
  infrastructure/openssl_password_hasher.cpp
  infrastructure/secure_token_generator.cpp)

target_include_directories(imagenote_identity_infrastructure
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_identity_infrastructure
  PUBLIC
    imagenote_identity_application
  PRIVATE
    imagenote_platform
    OpenSSL::Crypto)

imagenote_enable_warnings(imagenote_identity_infrastructure)

add_library(imagenote_identity_config STATIC
  config/identity_config.cpp)

target_include_directories(imagenote_identity_config
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_identity_config
  PUBLIC
    imagenote_shared
  PRIVATE
    imagenote_platform)

imagenote_enable_warnings(imagenote_identity_config)

add_library(imagenote_identity_http STATIC
  delivery/http/auth_middleware.cpp
  delivery/http/identity_dto.cpp
  delivery/http/identity_handlers.cpp)

target_include_directories(imagenote_identity_http
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_identity_http
  PUBLIC
    imagenote_identity_application
    imagenote_delivery_http)

imagenote_enable_warnings(imagenote_identity_http)

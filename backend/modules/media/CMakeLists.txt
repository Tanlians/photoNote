add_library(imagenote_media_domain STATIC
  domain/image_format.cpp)

target_include_directories(imagenote_media_domain
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_media_domain
  PUBLIC
    imagenote_shared)

imagenote_enable_warnings(imagenote_media_domain)

add_library(imagenote_media_application STATIC
  application/cleanup_orphan_media.cpp
  application/delete_image.cpp
  application/get_image.cpp
  application/get_media_reference.cpp
  application/upload_image.cpp)

target_include_directories(imagenote_media_application
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_media_application
  PUBLIC
    imagenote_media_domain
    imagenote_shared)

imagenote_enable_warnings(imagenote_media_application)

add_library(imagenote_media_infrastructure STATIC
  infrastructure/local_media_storage.cpp
  infrastructure/mysql_mapping.cpp
  infrastructure/mysql_media_repository.cpp
  infrastructure/openssl_content_hasher.cpp)

target_include_directories(imagenote_media_infrastructure
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_media_infrastructure
  PUBLIC
    imagenote_media_application
  PRIVATE
    imagenote_platform)

imagenote_enable_warnings(imagenote_media_infrastructure)

add_library(imagenote_media_http STATIC
  delivery/http/media_dto.cpp
  delivery/http/media_handlers.cpp)

target_include_directories(imagenote_media_http
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_media_http
  PUBLIC
    imagenote_media_application
    imagenote_delivery_http)

imagenote_enable_warnings(imagenote_media_http)

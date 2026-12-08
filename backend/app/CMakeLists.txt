add_library(imagenote_app STATIC
  application.cpp
  maintenance.cpp
  server_config.cpp)

target_include_directories(imagenote_app
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_link_libraries(imagenote_app
  PUBLIC
    imagenote_delivery_http
    imagenote_identity_application
    imagenote_identity_config
    imagenote_identity_http
    imagenote_identity_infrastructure
    imagenote_interaction_application
    imagenote_interaction_http
    imagenote_interaction_infrastructure
    imagenote_media_application
    imagenote_media_http
    imagenote_media_infrastructure
    imagenote_note_application
    imagenote_note_http
    imagenote_note_infrastructure
    imagenote_platform
    imagenote_shared
    brpc::brpc)

imagenote_enable_warnings(imagenote_app)

add_executable(imagenote_server main.cpp)
target_link_libraries(imagenote_server
  PRIVATE
    imagenote_app
    gflags::gflags
    brpc::brpc)
imagenote_enable_warnings(imagenote_server)

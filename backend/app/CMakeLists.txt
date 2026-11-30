add_library(imagenote_app STATIC
  application.cpp
  server_config.cpp)

target_include_directories(imagenote_app
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_link_libraries(imagenote_app
  PUBLIC
    imagenote_delivery_http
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

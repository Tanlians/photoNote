set(IMAGENOTE_GATEWAY_PROTO "${CMAKE_CURRENT_SOURCE_DIR}/../../../proto/gateway/http_gateway.proto")
protobuf_generate_cpp(IMAGENOTE_GATEWAY_PROTO_SRC IMAGENOTE_GATEWAY_PROTO_HDR
  "${IMAGENOTE_GATEWAY_PROTO}")

add_library(imagenote_gateway_proto STATIC ${IMAGENOTE_GATEWAY_PROTO_SRC})
target_include_directories(imagenote_gateway_proto
  PUBLIC
    ${CMAKE_CURRENT_BINARY_DIR})
set_target_properties(imagenote_gateway_proto PROPERTIES
  INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(imagenote_gateway_proto
  PUBLIC
    protobuf::libprotobuf)

add_library(imagenote_delivery_http STATIC
  client_ip.cpp
  gateway_core.cpp
  gateway_service.cpp
  handlers/health_handler.cpp
  http_status.cpp
  json_object.cpp
  json_reader.cpp
  json_response.cpp
  multipart.cpp
  query_string.cpp
  router.cpp)

target_include_directories(imagenote_delivery_http
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_delivery_http
  PUBLIC
    imagenote_shared
    imagenote_gateway_proto
    brpc::brpc
  PRIVATE
    Threads::Threads)

imagenote_enable_warnings(imagenote_delivery_http)

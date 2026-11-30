cmake_minimum_required(VERSION 3.16...3.28)
project(http_demo CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(DEFINED ENV{BRPC_INCLUDE})
    set(BRPC_INCLUDE_DIR "$ENV{BRPC_INCLUDE}" CACHE PATH "brpc include directory")
endif()
if(NOT BRPC_INCLUDE_DIR)
    set(BRPC_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../brpc-1.18.0/build/output/include")
endif()

if(DEFINED ENV{BRPC_LIB})
    set(BRPC_LIB_DIR "$ENV{BRPC_LIB}" CACHE PATH "brpc library directory")
endif()
if(NOT BRPC_LIB_DIR)
    set(BRPC_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../brpc-1.18.0/build/output/lib")
endif()

find_package(Threads REQUIRED)
find_package(Protobuf REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

find_path(GFLAGS_INCLUDE_PATH NAMES gflags/gflags.h)
find_library(GFLAGS_LIBRARY NAMES gflags)
find_path(LEVELDB_INCLUDE_PATH NAMES leveldb/db.h)
find_library(LEVELDB_LIB NAMES leveldb)
find_library(BRPC_LIBRARY NAMES brpc PATHS "${BRPC_LIB_DIR}" NO_DEFAULT_PATH)

foreach(_required
        BRPC_INCLUDE_DIR BRPC_LIBRARY GFLAGS_INCLUDE_PATH GFLAGS_LIBRARY
        LEVELDB_INCLUDE_PATH LEVELDB_LIB)
    if(NOT ${_required})
        message(FATAL_ERROR "Missing dependency: ${_required}. Source ../env.sh first.")
    endif()
endforeach()

protobuf_generate_cpp(DEMO_PROTO_SRC DEMO_PROTO_HDR demo.proto)

add_executable(http_demo server.cpp ${DEMO_PROTO_SRC})
target_include_directories(http_demo PRIVATE
    "${BRPC_INCLUDE_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${GFLAGS_INCLUDE_PATH}"
    "${LEVELDB_INCLUDE_PATH}"
    ${OPENSSL_INCLUDE_DIR}
)
target_compile_options(http_demo PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(http_demo PRIVATE
    "${BRPC_LIBRARY}"
    "${GFLAGS_LIBRARY}"
    ${PROTOBUF_LIBRARIES}
    "${LEVELDB_LIB}"
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
    ZLIB::ZLIB
    dl
)

cmake_minimum_required(VERSION 3.16)
project(imagenote VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Dependency locations. Prefer the environment exported by env.sh, with
# repository-relative fallbacks so a fresh checkout configures without it.
if(DEFINED ENV{BRPC_LIB} AND NOT "$ENV{BRPC_LIB}" STREQUAL "")
  set(IMAGENOTE_BRPC_LIB_DIR "$ENV{BRPC_LIB}")
else()
  set(IMAGENOTE_BRPC_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/brpc-1.18.0/build/output/lib")
endif()

if(DEFINED ENV{BRPC_INCLUDE} AND NOT "$ENV{BRPC_INCLUDE}" STREQUAL "")
  set(IMAGENOTE_BRPC_INCLUDE_DIR "$ENV{BRPC_INCLUDE}")
else()
  set(IMAGENOTE_BRPC_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/brpc-1.18.0/build/output/include")
endif()

if(DEFINED ENV{BRPC_DEPS} AND NOT "$ENV{BRPC_DEPS}" STREQUAL "")
  set(IMAGENOTE_DEPS_PREFIX "$ENV{BRPC_DEPS}")
else()
  set(IMAGENOTE_DEPS_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/.deps/prefix")
endif()

include(CompilerWarnings)
include(Dependencies)
include(GoogleTest)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# env.sh does not put BRPC_LIB on LD_LIBRARY_PATH, so bake both dependency lib
# directories into build and install RPATHs. These paths are absolute and
# derived from env.sh or the fallbacks above, never hardcoded to a user home.
set(CMAKE_BUILD_RPATH "${IMAGENOTE_BRPC_LIB_DIR};${IMAGENOTE_DEPS_PREFIX}/lib")
set(CMAKE_INSTALL_RPATH "${IMAGENOTE_BRPC_LIB_DIR};${IMAGENOTE_DEPS_PREFIX}/lib")

enable_testing()
add_subdirectory(backend)
add_subdirectory(tests)

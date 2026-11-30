include_guard(GLOBAL)

# Fallbacks for direct inclusion without the root CMakeLists.txt.
if(NOT DEFINED IMAGENOTE_DEPS_PREFIX OR IMAGENOTE_DEPS_PREFIX STREQUAL "")
  if(DEFINED ENV{BRPC_DEPS} AND NOT "$ENV{BRPC_DEPS}" STREQUAL "")
    set(IMAGENOTE_DEPS_PREFIX "$ENV{BRPC_DEPS}")
  else()
    get_filename_component(IMAGENOTE_DEPS_PREFIX "${CMAKE_CURRENT_LIST_DIR}/../.deps/prefix" ABSOLUTE)
  endif()
endif()
if(NOT DEFINED IMAGENOTE_BRPC_LIB_DIR OR IMAGENOTE_BRPC_LIB_DIR STREQUAL "")
  if(DEFINED ENV{BRPC_LIB} AND NOT "$ENV{BRPC_LIB}" STREQUAL "")
    set(IMAGENOTE_BRPC_LIB_DIR "$ENV{BRPC_LIB}")
  else()
    get_filename_component(IMAGENOTE_BRPC_LIB_DIR
      "${CMAKE_CURRENT_LIST_DIR}/../brpc-1.18.0/build/output/lib" ABSOLUTE)
  endif()
endif()
if(NOT DEFINED IMAGENOTE_BRPC_INCLUDE_DIR OR IMAGENOTE_BRPC_INCLUDE_DIR STREQUAL "")
  if(DEFINED ENV{BRPC_INCLUDE} AND NOT "$ENV{BRPC_INCLUDE}" STREQUAL "")
    set(IMAGENOTE_BRPC_INCLUDE_DIR "$ENV{BRPC_INCLUDE}")
  else()
    get_filename_component(IMAGENOTE_BRPC_INCLUDE_DIR
      "${CMAKE_CURRENT_LIST_DIR}/../brpc-1.18.0/build/output/include" ABSOLUTE)
  endif()
endif()

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

# Protobuf 3.12.4 lives in the user-local dependency prefix alongside brpc.
list(PREPEND CMAKE_PREFIX_PATH "${IMAGENOTE_DEPS_PREFIX}")
find_package(Protobuf REQUIRED)

find_path(GFLAGS_INCLUDE_DIR
  NAMES gflags/gflags.h
  HINTS "${IMAGENOTE_DEPS_PREFIX}/include"
  DOC "gflags include directory")
find_library(GFLAGS_LIBRARY
  NAMES gflags
  HINTS "${IMAGENOTE_DEPS_PREFIX}/lib"
  DOC "gflags library")

find_path(LEVELDB_INCLUDE_DIR
  NAMES leveldb/db.h
  HINTS "${IMAGENOTE_DEPS_PREFIX}/include"
  DOC "leveldb include directory")
find_library(LEVELDB_LIBRARY
  NAMES leveldb
  HINTS "${IMAGENOTE_DEPS_PREFIX}/lib"
  DOC "leveldb library")

find_path(BRPC_INCLUDE_DIR
  NAMES brpc/server.h
  HINTS "${IMAGENOTE_BRPC_INCLUDE_DIR}"
  DOC "brpc include directory")
find_library(BRPC_LIBRARY
  NAMES brpc
  HINTS "${IMAGENOTE_BRPC_LIB_DIR}"
  DOC "brpc library")

if(NOT GFLAGS_INCLUDE_DIR OR NOT GFLAGS_LIBRARY)
  message(FATAL_ERROR
    "gflags not found. Expected gflags/gflags.h and libgflags under "
    "'${IMAGENOTE_DEPS_PREFIX}'. Source env.sh or set BRPC_DEPS.")
endif()
if(NOT LEVELDB_INCLUDE_DIR OR NOT LEVELDB_LIBRARY)
  message(FATAL_ERROR
    "leveldb not found. Expected leveldb/db.h and libleveldb under "
    "'${IMAGENOTE_DEPS_PREFIX}'. Source env.sh or set BRPC_DEPS.")
endif()
if(NOT BRPC_INCLUDE_DIR OR NOT BRPC_LIBRARY)
  message(FATAL_ERROR
    "brpc 1.18.0 not found. Expected brpc/server.h under "
    "'${IMAGENOTE_BRPC_INCLUDE_DIR}' and libbrpc under "
    "'${IMAGENOTE_BRPC_LIB_DIR}'. Source env.sh or set BRPC_INCLUDE/BRPC_LIB.")
endif()

if(NOT TARGET gflags::gflags)
  add_library(gflags::gflags UNKNOWN IMPORTED)
  set_target_properties(gflags::gflags PROPERTIES
    IMPORTED_LOCATION "${GFLAGS_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${GFLAGS_INCLUDE_DIR}"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${GFLAGS_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES "Threads::Threads")
endif()

if(NOT TARGET leveldb::leveldb)
  add_library(leveldb::leveldb UNKNOWN IMPORTED)
  set_target_properties(leveldb::leveldb PROPERTIES
    IMPORTED_LOCATION "${LEVELDB_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${LEVELDB_INCLUDE_DIR}"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${LEVELDB_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES "Threads::Threads")
endif()

if(NOT TARGET brpc::brpc)
  set(_imagenote_brpc_link_libraries
    gflags::gflags
    leveldb::leveldb
    Threads::Threads
    ${CMAKE_DL_LIBS}
    OpenSSL::SSL
    OpenSSL::Crypto
    ZLIB::ZLIB)

  if(TARGET protobuf::libprotobuf)
    list(APPEND _imagenote_brpc_link_libraries protobuf::libprotobuf)
  else()
    list(APPEND _imagenote_brpc_link_libraries "${Protobuf_LIBRARIES}")
  endif()

  add_library(brpc::brpc UNKNOWN IMPORTED)
  set_target_properties(brpc::brpc PROPERTIES
    IMPORTED_LOCATION "${BRPC_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${BRPC_INCLUDE_DIR}"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${BRPC_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES "${_imagenote_brpc_link_libraries}")
  unset(_imagenote_brpc_link_libraries)
endif()

include_guard(GLOBAL)

if(NOT DEFINED IMAGENOTE_DEPS_PREFIX OR IMAGENOTE_DEPS_PREFIX STREQUAL "")
  if(DEFINED ENV{BRPC_DEPS} AND NOT "$ENV{BRPC_DEPS}" STREQUAL "")
    set(IMAGENOTE_DEPS_PREFIX "$ENV{BRPC_DEPS}")
  else()
    get_filename_component(IMAGENOTE_DEPS_PREFIX "${CMAKE_CURRENT_LIST_DIR}/../.deps/prefix" ABSOLUTE)
  endif()
endif()

if(NOT TARGET Threads::Threads)
  find_package(Threads REQUIRED)
endif()

# GoogleTest 1.11 is installed as a user-local package (headers plus
# precompiled static libraries). No FetchContent or network access is used.
find_path(GTEST_INCLUDE_DIR
  NAMES gtest/gtest.h
  HINTS "${IMAGENOTE_DEPS_PREFIX}/include"
  DOC "GoogleTest include directory")
find_library(GTEST_LIBRARY
  NAMES gtest
  HINTS "${IMAGENOTE_DEPS_PREFIX}/lib"
  DOC "GoogleTest library")
find_library(GTEST_MAIN_LIBRARY
  NAMES gtest_main
  HINTS "${IMAGENOTE_DEPS_PREFIX}/lib"
  DOC "GoogleTest main library")

if(NOT GTEST_INCLUDE_DIR OR NOT GTEST_LIBRARY OR NOT GTEST_MAIN_LIBRARY)
  message(FATAL_ERROR
    "GoogleTest 1.11 not found. Expected gtest/gtest.h, libgtest.a and "
    "libgtest_main.a under '${IMAGENOTE_DEPS_PREFIX}'. Source env.sh or "
    "set BRPC_DEPS.")
endif()

if(NOT TARGET GTest::gtest)
  add_library(GTest::gtest UNKNOWN IMPORTED)
  set_target_properties(GTest::gtest PROPERTIES
    IMPORTED_LOCATION "${GTEST_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${GTEST_INCLUDE_DIR}"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${GTEST_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES "Threads::Threads")
endif()

if(NOT TARGET GTest::gtest_main)
  add_library(GTest::gtest_main UNKNOWN IMPORTED)
  set_target_properties(GTest::gtest_main PROPERTIES
    IMPORTED_LOCATION "${GTEST_MAIN_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${GTEST_INCLUDE_DIR}"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${GTEST_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES "GTest::gtest;Threads::Threads")
endif()

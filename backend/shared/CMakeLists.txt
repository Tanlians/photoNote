add_library(imagenote_shared STATIC
  observability/request_id.cpp
  types/object_key.cpp)

# backend/ is the include root for shared headers, so consumers include
# "shared/result.h", "shared/ports/random.h", and so on.
target_include_directories(imagenote_shared
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..)

imagenote_enable_warnings(imagenote_shared)

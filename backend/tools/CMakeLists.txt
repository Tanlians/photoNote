add_executable(imagenote_migrate migrate_main.cpp)
target_link_libraries(imagenote_migrate
  PRIVATE
    imagenote_platform
    gflags::gflags)
imagenote_enable_warnings(imagenote_migrate)

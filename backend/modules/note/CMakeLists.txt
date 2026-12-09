add_library(imagenote_note_domain STATIC
  domain/note.cpp
  domain/note_cursor.cpp
  domain/ranking_cursor.cpp)

target_include_directories(imagenote_note_domain
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_note_domain
  PUBLIC
    imagenote_shared)

imagenote_enable_warnings(imagenote_note_domain)

add_library(imagenote_note_application STATIC
  application/create_note.cpp
  application/delete_note.cpp
  application/get_note.cpp
  application/get_note_reference.cpp
  application/list_notes.cpp
  application/list_rankings.cpp
  application/list_user_notes.cpp
  application/update_note.cpp)

target_include_directories(imagenote_note_application
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_note_application
  PUBLIC
    imagenote_note_domain
    imagenote_shared)

imagenote_enable_warnings(imagenote_note_application)

add_library(imagenote_note_infrastructure STATIC
  infrastructure/media_lookup_adapter.cpp
  infrastructure/mysql_mapping.cpp
  infrastructure/mysql_note_media_reference_checker.cpp
  infrastructure/mysql_note_repository.cpp)

target_include_directories(imagenote_note_infrastructure
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_note_infrastructure
  PUBLIC
    imagenote_media_application
    imagenote_note_application
  PRIVATE
    imagenote_platform)

imagenote_enable_warnings(imagenote_note_infrastructure)

add_library(imagenote_note_http STATIC
  delivery/http/note_dto.cpp
  delivery/http/note_handlers.cpp)

target_include_directories(imagenote_note_http
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_note_http
  PUBLIC
    imagenote_note_application
    imagenote_delivery_http)

imagenote_enable_warnings(imagenote_note_http)

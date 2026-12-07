add_library(imagenote_interaction_domain STATIC
  domain/comment.cpp)

target_include_directories(imagenote_interaction_domain
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_interaction_domain
  PUBLIC
    imagenote_shared)

imagenote_enable_warnings(imagenote_interaction_domain)

add_library(imagenote_interaction_application STATIC
  application/add_comment.cpp
  application/delete_comment.cpp
  application/get_interaction_summary.cpp
  application/get_like_state.cpp
  application/like_note.cpp
  application/list_comments.cpp
  application/unlike_note.cpp)

target_include_directories(imagenote_interaction_application
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_interaction_application
  PUBLIC
    imagenote_interaction_domain
    imagenote_shared)

imagenote_enable_warnings(imagenote_interaction_application)

add_library(imagenote_interaction_infrastructure STATIC
  infrastructure/mysql_comment_repository.cpp
  infrastructure/mysql_like_repository.cpp
  infrastructure/mysql_mapping.cpp
  infrastructure/note_lookup_adapter.cpp)

target_include_directories(imagenote_interaction_infrastructure
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_interaction_infrastructure
  PUBLIC
    imagenote_interaction_application
    imagenote_note_application
  PRIVATE
    imagenote_platform)

imagenote_enable_warnings(imagenote_interaction_infrastructure)

add_library(imagenote_interaction_http STATIC
  delivery/http/comment_dto.cpp
  delivery/http/interaction_handlers.cpp)

target_include_directories(imagenote_interaction_http
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

target_link_libraries(imagenote_interaction_http
  PUBLIC
    imagenote_interaction_application
    imagenote_delivery_http)

imagenote_enable_warnings(imagenote_interaction_http)

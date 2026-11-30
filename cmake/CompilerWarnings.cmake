include_guard(GLOBAL)

# Enable strict warnings for project-owned targets only. Third-party headers
# are included through imported targets marked SYSTEM, so they are unaffected.
function(imagenote_enable_warnings target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "imagenote_enable_warnings: unknown target '${target}'")
  endif()

  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options("${target}" PRIVATE -Wall -Wextra -Wpedantic -Werror)
  else()
    message(WARNING
      "imagenote_enable_warnings: no warning flags defined for compiler "
      "'${CMAKE_CXX_COMPILER_ID}'; target '${target}' builds without -Werror")
  endif()
endfunction()

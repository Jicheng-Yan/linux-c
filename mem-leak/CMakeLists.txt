cmake_minimum_required(VERSION 3.15)
project(mem_leak_demo CXX)

# Options
option(ENABLE_ASAN "Enable AddressSanitizer globally for better leak detection" OFF)
option(ENABLE_ASAN_APP "Enable ASan for app only" OFF)
option(ENABLE_ASAN_PLUGIN "Enable ASan for plugin only" OFF)
option(ENABLE_ASAN_INNER "Enable ASan for inner only" OFF)

# Debug symbols and gprof
option(ENABLE_DEBUG_SYMBOLS "Add -g debug symbols to targets (in addition to build type)" OFF)
option(ENABLE_GPROF "Enable gprof instrumentation (-pg) for all targets" OFF)
option(ENABLE_GPROF_APP "Enable gprof only for app" OFF)
option(ENABLE_GPROF_PLUGIN "Enable gprof only for plugin" OFF)
option(ENABLE_GPROF_INNER "Enable gprof only for inner" OFF)

# Output dirs
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Common warnings
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Sanitizer flags (optional)
function(apply_asan target_name)
  if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target_name} PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(${target_name} PRIVATE -fsanitize=address)
  endif()
endfunction()

function(apply_debug_symbols target_name)
  if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target_name} PRIVATE -g)
  endif()
endfunction()

function(apply_gprof target_name)
  if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target_name} PRIVATE -pg)
    target_link_options(${target_name} PRIVATE -pg)
  endif()
endfunction()

# Ensure shared libs are PIC
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Project-wide include directory (for TraceScope.h and similar headers)
include_directories(${CMAKE_SOURCE_DIR}/include)

# RPATH so executables find libs in build tree
set(CMAKE_BUILD_RPATH "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_INSTALL_RPATH "${CMAKE_BINARY_DIR}/lib")

add_subdirectory(libs/inner)
add_subdirectory(libs/plugin)
add_subdirectory(src)

include(CTest)
enable_testing()

add_test(NAME run_mem_leak_app COMMAND ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/mem_leak_app)
set_tests_properties(run_mem_leak_app PROPERTIES
  PASS_REGULAR_EXPRESSION "mem-leak demo starting"
)

add_custom_target(valgrind_run
  COMMAND ${CMAKE_COMMAND} -E env LD_LIBRARY_PATH=${CMAKE_LIBRARY_OUTPUT_DIRECTORY}:$ENV{LD_LIBRARY_PATH}
          valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=definite,indirect,possible --error-exitcode=1
          ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/mem_leak_app
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  COMMENT "Running mem_leak_app under Valgrind to detect leaks"
)

# Gprof run helper target (calls script)
add_custom_target(gprof_run
  COMMAND ${CMAKE_COMMAND} -E env
    BUILD_DIR=${CMAKE_BINARY_DIR}
    BIN_DIR=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
    LIB_DIR=${CMAKE_LIBRARY_OUTPUT_DIRECTORY}
    ${CMAKE_SOURCE_DIR}/tools/profile_gprof.sh
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  COMMENT "Running mem_leak_app with gprof, generating gprof.txt and call_graph.svg"
)

add_custom_target(gprof_tools_setup
  COMMAND ${CMAKE_SOURCE_DIR}/tools/setup_gprof2dot_venv.sh
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  COMMENT "Creating .venv and installing gprof2dot locally (no root)"
)

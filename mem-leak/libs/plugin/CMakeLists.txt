add_library(plugin SHARED plugin.cpp)

set_target_properties(plugin PROPERTIES
  OUTPUT_NAME plugin
  VERSION 1.0
  SOVERSION 1
)

target_include_directories(plugin PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Link to dl for dynamic loading
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_link_libraries(plugin PRIVATE dl)
endif()

if (ENABLE_ASAN OR ENABLE_ASAN_PLUGIN)
  apply_asan(plugin)
endif()

if (ENABLE_DEBUG_SYMBOLS)
  apply_debug_symbols(plugin)
endif()

if (ENABLE_GPROF OR ENABLE_GPROF_PLUGIN)
  apply_gprof(plugin)
endif()

add_library(inner SHARED inner.cpp)

# Public header for potential consumers
set_target_properties(inner PROPERTIES
  OUTPUT_NAME inner
  VERSION 1.0
  SOVERSION 1
)

target_include_directories(inner PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if (ENABLE_ASAN OR ENABLE_ASAN_INNER)
  apply_asan(inner)
endif()

if (ENABLE_DEBUG_SYMBOLS)
  apply_debug_symbols(inner)
endif()

if (ENABLE_GPROF OR ENABLE_GPROF_INNER)
  apply_gprof(inner)
endif()

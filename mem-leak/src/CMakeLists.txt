add_executable(mem_leak_app main.cpp)

# Link dl for dynamic loading from main as well
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_link_libraries(mem_leak_app PRIVATE dl)
endif()

if (ENABLE_ASAN OR ENABLE_ASAN_APP)
  apply_asan(mem_leak_app)
endif()

if (ENABLE_DEBUG_SYMBOLS)
  apply_debug_symbols(mem_leak_app)
endif()

if (ENABLE_GPROF OR ENABLE_GPROF_APP)
  apply_gprof(mem_leak_app)
endif()

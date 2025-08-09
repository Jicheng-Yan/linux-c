# mem-leak demo

A small CMake-based C++ project demonstrating memory leak detection across:
- Main executable leaks > 30MB
- A plugin shared library loaded with `dlopen` leaks > 30MB
- The plugin then loads another shared library which leaks > 30MB
- Handles are intentionally not `dlclose`'d to also leak module references
- Leak variants: new[]/malloc/calloc/strdup leaks, STL container capacity retention, mmap leaks, FILE*/fd leaks, detached thread leaks

Entry points for a clear call graph:
- App orchestrator: `main_entry`
- Plugin export: `plugin_entry` (keeps `plugin_leak_and_load_inner` as a backward-compatible alias)
- Inner export: `inner_entry` (keeps `inner_leak` as a backward-compatible alias)

Build types supported: Debug and Release (default Release). Optional AddressSanitizer via `-DENABLE_ASAN=ON`. You can also enable per-target ASan: `-DENABLE_ASAN_APP=ON`, `-DENABLE_ASAN_PLUGIN=ON`, `-DENABLE_ASAN_INNER=ON`.
Debug symbols: enable `-DENABLE_DEBUG_SYMBOLS=ON`.
Gprof profiling: enable `-DENABLE_GPROF=ON` (or `ENABLE_GPROF_APP/PLUGIN/INNER`).

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

Or with Release:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Or with AddressSanitizer (recommended for seeing leaks reported on exit):

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON
cmake --build build -j
```

## Run

```
./build/bin/mem_leak_app
```

The app prints messages and then sleeps briefly so you can observe memory usage with `top/htop`. With ASan enabled, you'll see a leak summary at process exit.

Notes:
- RPATH is set so the executable finds `libplugin.so` and `libinner.so` from `build/lib`.
- If dlopen fails, ensure you're running the binary from the build output path or set `LD_LIBRARY_PATH=build/lib`.

## Tracing call flow (indented logs)

This repo includes a tiny RAII tracer (`include/TraceScope.h`). Key entry points use `TRACE_SCOPE` so you get clean, indented logs showing call entry/exit and durations.

Capture stderr to a file:

```
./build/bin/mem_leak_app 2> build/profile/trace.log
cat build/profile/trace.log
```

Macros:
- `TRACE_SCOPE("name")` — traces the current scope
- `TRACE_FUNC()` — shorthand using the function name

## Tests and Valgrind

Run the basic smoke test via CTest:

```
ctest --test-dir build -V
```

Run under Valgrind to see leak reports (expects non-zero exit for leaks):

```
cmake --build build --target valgrind_run
```

## Profiling with gprof

Enable gprof and debug symbols when configuring:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DENABLE_DEBUG_SYMBOLS=ON -DENABLE_GPROF=ON
cmake --build build -j
```

First-time setup (installs gprof2dot into a local venv to avoid system pip restrictions):

```
cmake --build build --target gprof_tools_setup
```

Run the profiling helper target (produces `build/profile/gprof.txt` and `build/profile/call_graph.svg` if Graphviz is installed):

```
cmake --build build --target gprof_run
```

If tools are missing, either use the provided setup target above or install system-wide:

```
sudo apt-get install graphviz
pipx install gprof2dot    # or: pip install --user gprof2dot
```

## Sequence diagram

```mermaid
sequenceDiagram
	actor User
	participant App as mem_leak_app (main)
	participant Plugin as libplugin.so
	participant Inner as libinner.so
	participant OS as Loader/OS

	User->>App: run()
	App->>App: leak via new[] (4x10MB)
	App->>App: leak via calloc/strdup
	App->>App: retain STL capacity (~16MB)
	App->>App: mmap leak (~8MB)
	App->>App: FILE*/fd leaks
	App->>App: spawn detached thread (2MB leak)

	App->>OS: dlopen(libplugin.so)
	OS-->>App: handle (kept open)

	App->>Plugin: dlsym(plugin_entry) (fallback: plugin_leak_and_load_inner)
	Plugin-->>App: function ptr
	App->>Plugin: plugin_entry(path to libinner.so)

	Plugin->>Plugin: leak via new[] (2x16MB)
	Plugin->>Plugin: retain STL capacity (~16MB)
	Plugin->>Plugin: mmap leak (~8MB)
	Plugin->>Plugin: FILE*/fd leaks
	Plugin->>Plugin: spawn detached thread (2MB leak)

	Plugin->>OS: dlopen(libinner.so)
	OS-->>Plugin: handle (kept open)

	Plugin->>Inner: dlsym(inner_entry) (fallback: inner_leak)
	Inner-->>Plugin: function ptr
	Plugin->>Inner: inner_entry()

	Inner->>Inner: leak via new[]/malloc (>=32MB)
	Inner->>Inner: calloc/strdup leaks
	Inner->>Inner: retain STL capacity (~32MB)
	Inner->>Inner: mmap leak (~16MB)
	Inner->>Inner: FILE*/fd leaks
	Inner->>Inner: spawn detached thread (4MB leak)

	Plugin-->>App: return
	App-->>User: print summaries and sleep(3s)

	Note over App,Plugin: Neither dlclose(handle)\nintentionally leaks module refs
```

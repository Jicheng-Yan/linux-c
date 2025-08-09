#include <dlfcn.h>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <vector>
#include <thread>
#include <chrono>
#include <cstdio>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include "TraceScope.h"

namespace plugin_detail {
void plugin_leak_new() {
    static std::vector<void*> plugin_leaks;
    const size_t size_each = 16 * 1024 * 1024; // 16MB
    for (int i = 0; i < 2; ++i) {
        char* block = new (std::nothrow) char[size_each];
        if (block) { std::memset(block, 0xCC, size_each); plugin_leaks.push_back(block); }
    }
    std::cout << "plugin_leak_new: ~" << (plugin_leaks.size() * size_each) / (1024*1024) << " MB\n";
}
void plugin_retain_stl() {
    static std::vector<char> retained;
    if (retained.capacity() < 16u * 1024u * 1024u) {
        retained.reserve(16u * 1024u * 1024u);
        retained.resize(16u * 1024u * 1024u, '\0');
        retained.clear();
    }
}
void plugin_mmap_leak() {
    static std::vector<void*> mmaps;
    void* map = mmap(nullptr, 8 * 1024 * 1024, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map && map != MAP_FAILED) { std::memset(map, 0xCD, 4096); mmaps.push_back(map); }
}
void plugin_file_fd_leak() {
    static std::vector<FILE*> files;
    for (int i = 0; i < 2; ++i) { FILE* f = std::fopen("/dev/null", "w"); if (f) files.push_back(f); }
    static std::vector<int> fds;
    for (int i = 0; i < 2; ++i) { int fd = ::open("/dev/zero", O_RDONLY); if (fd >= 0) fds.push_back(fd); }
}
void plugin_detached_thread_leak() {
    std::thread([]{
        void* p = std::malloc(2 * 1024 * 1024);
        if (p) std::memset(p, 0xCE, 4096);
        std::this_thread::sleep_for(std::chrono::seconds(30));
    }).detach();
}
}

extern "C" {
void plugin_entry(const char* innerLibPath) {
    TRACE_SCOPE("plugin_entry");
    plugin_detail::plugin_leak_new();
    plugin_detail::plugin_retain_stl();
    plugin_detail::plugin_mmap_leak();
    plugin_detail::plugin_file_fd_leak();
    plugin_detail::plugin_detached_thread_leak();

    void* handle = dlopen(innerLibPath, RTLD_NOW);
    if (!handle) {
        std::cerr << "plugin: failed to dlopen '" << innerLibPath << "': " << dlerror() << "\n";
        return;
    }
    using inner_fn_t = void (*)();
    dlerror();
    // Prefer inner_entry for clarity; fallback to inner_leak for compatibility
    inner_fn_t inner_entry = reinterpret_cast<inner_fn_t>(dlsym(handle, "inner_entry"));
    const char* err = dlerror();
    if (err) {
        dlerror();
        inner_entry = reinterpret_cast<inner_fn_t>(dlsym(handle, "inner_leak"));
        err = dlerror();
    }
    if (err) {
        std::cerr << "plugin: dlsym(inner_entry/inner_leak) failed: " << err << "\n";
        return;
    }
    inner_entry();
    // intentionally not dlclose(handle)
}

// Backwards-compatible name kept
void plugin_leak_and_load_inner(const char* innerLibPath) { plugin_entry(innerLibPath); }
}

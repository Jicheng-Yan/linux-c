#include <iostream>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include "TraceScope.h"

namespace inner_detail {
void inner_leak_new_and_malloc() {
    static std::vector<void*> leaks;
    const size_t size_each = 8 * 1024 * 1024;
    for (int i = 0; i < 4; ++i) {
        char* p = new(std::nothrow) char[size_each];
        if (p) { std::memset(p, 0xAB, 4096); leaks.push_back(p); }
    }
    void* m = std::malloc(8 * 1024 * 1024);
    if (m) { std::memset(m, 0xBC, 4096); leaks.push_back(m); }
}

void inner_leak_calloc_strdup() {
    static std::vector<void*> cl;
    void* c = std::calloc(2 * 1024 * 1024, 1);
    if (c) cl.push_back(c);
    static std::vector<char*> duped;
    for (int i = 0; i < 400; ++i) { char* s = ::strdup("inner strdup leak ..."); if (s) duped.push_back(s); }
}

void inner_retain_stl() {
    static std::vector<char> retained;
    if (retained.capacity() < 12u * 1024u * 1024u) {
        retained.reserve(12u * 1024u * 1024u);
        retained.resize(12u * 1024u * 1024u, '\0');
        retained.clear();
    }
}

void inner_mmap_leak() {
    static std::vector<void*> maps;
    void* map = mmap(nullptr, 6 * 1024 * 1024, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map && map != MAP_FAILED) { std::memset(map, 0xCD, 4096); maps.push_back(map); }
}

void inner_file_fd_leak() {
    static std::vector<FILE*> files;
    for (int i = 0; i < 2; ++i) { FILE* f = std::fopen("/dev/null", "w"); if (f) files.push_back(f); }
    static std::vector<int> fds;
    for (int i = 0; i < 2; ++i) { int fd = ::open("/dev/zero", O_RDONLY); if (fd >= 0) fds.push_back(fd); }
}

void inner_detached_thread_leak() {
    std::thread([]{
        void* p = std::malloc(2 * 1024 * 1024);
        if (p) std::memset(p, 0xEF, 4096);
        std::this_thread::sleep_for(std::chrono::seconds(30));
    }).detach();
}
} // namespace inner_detail

extern "C" {
void inner_entry() {
    TRACE_SCOPE("inner_entry");
    std::cout << "inner: entry begin\n";
    inner_detail::inner_leak_new_and_malloc();
    inner_detail::inner_leak_calloc_strdup();
    inner_detail::inner_retain_stl();
    inner_detail::inner_mmap_leak();
    inner_detail::inner_file_fd_leak();
    inner_detail::inner_detached_thread_leak();
    std::cout << "inner: entry end\n";
}

// Backwards-compatible symbol used earlier in the project
void inner_leak() { inner_entry(); }
}

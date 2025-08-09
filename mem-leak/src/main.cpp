#include <dlfcn.h>
#include <iostream>
#include <vector>
#include <new>
#include <cstring>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <unistd.h>
#include <limits.h>
#include <libgen.h>
#include <string>
#include <sys/mman.h>
#include <fcntl.h>
#include <cstdio>
#include "TraceScope.h"

// Resolve absolute path to shared libraries relative to the executable
static std::string get_build_lib_path(const char* libName) {
    char exePath[PATH_MAX] = {0};
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len <= 0) return std::string(libName);
    exePath[len] = '\0';
    char tmp[PATH_MAX];
    std::strncpy(tmp, exePath, sizeof(tmp));
    tmp[sizeof(tmp)-1] = '\0';
    char* dir = dirname(tmp);
    std::string exeDir = dir ? std::string(dir) : std::string(".");
    return exeDir + "/../lib/" + libName;
}

namespace app_detail {
void leak_new_blocks() {
    static std::vector<void*> app_leaks;
    const size_t size_each = 10 * 1024 * 1024;
    for (int i = 0; i < 4; ++i) {
        char* block = new (std::nothrow) char[size_each];
        if (block) { std::memset(block, 0xDD, size_each); app_leaks.push_back(block); }
    }
}

void leak_calloc_strdup() {
    static std::vector<void*> app_leaks2;
    void* c = std::calloc(4 * 1024 * 1024, 1);
    if (c) app_leaks2.push_back(c);
    static std::vector<char*> duped;
    for (int i = 0; i < 500; ++i) {
        char* s = ::strdup("app strdup leak ....................................................");
        if (s) duped.push_back(s);
    }
}

void retain_stl() {
    static std::vector<char> retained;
    if (retained.capacity() < 16u * 1024u * 1024u) {
        retained.reserve(16u * 1024u * 1024u);
        retained.resize(16u * 1024u * 1024u, '\0');
        retained.clear();
    }
}

void mmap_leak() {
    static std::vector<void*> mmaps;
    void* map = mmap(nullptr, 8 * 1024 * 1024, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map && map != MAP_FAILED) { std::memset(map, 0xDF, 4096); mmaps.push_back(map); }
}

void file_fd_leak() {
    static std::vector<FILE*> files;
    for (int i = 0; i < 2; ++i) { FILE* f = std::fopen("/dev/null", "w"); if (f) files.push_back(f); }
    static std::vector<int> fds;
    for (int i = 0; i < 2; ++i) { int fd = ::open("/dev/zero", O_RDONLY); if (fd >= 0) fds.push_back(fd); }
}

void detached_thread_leak() {
    std::thread([]{
        void* p = std::malloc(2 * 1024 * 1024);
        if (p) std::memset(p, 0xDE, 4096);
        std::this_thread::sleep_for(std::chrono::seconds(30));
    }).detach();
}
} // namespace app_detail

static void main_entry() {
    TRACE_SCOPE("main_entry");
    std::cout << "mem-leak demo starting...\n";
    app_detail::leak_new_blocks();
    app_detail::leak_calloc_strdup();
    app_detail::retain_stl();
    app_detail::mmap_leak();
    app_detail::file_fd_leak();
    app_detail::detached_thread_leak();
    std::cout << "app: leak sequence complete\n";

    std::string pluginPath = get_build_lib_path("libplugin.so");
    void* handle = dlopen(pluginPath.c_str(), RTLD_NOW);
    if (!handle) {
        std::cerr << "app: dlopen('" << pluginPath << "') failed: " << dlerror() << "\n";
        std::cerr << "Hint: ensure you run from build/bin with RPATH to ../lib present." << std::endl;
        return;
    }

    using plugin_fn_t = void (*)(const char*);
    dlerror();
    // Prefer plugin_entry for clarity; fallback to old name
    plugin_fn_t plugin_entry = reinterpret_cast<plugin_fn_t>(dlsym(handle, "plugin_entry"));
    const char* err = dlerror();
    if (err) {
        dlerror();
        plugin_entry = reinterpret_cast<plugin_fn_t>(dlsym(handle, "plugin_leak_and_load_inner"));
        err = dlerror();
    }
    if (err) {
        std::cerr << "app: dlsym(plugin_entry/plugin_leak_and_load_inner) failed: " << err << "\n";
        return;
    }

    std::string innerPath = get_build_lib_path("libinner.so");
    plugin_entry(innerPath.c_str());

    std::cout << "mem-leak demo done (intentionally leaking).\n";
    std::cout << "Sleeping for 3 seconds...\n";
    std::this_thread::sleep_for(std::chrono::seconds(3));
}

int main() {
    TRACE_SCOPE("main");
    main_entry();
    return 0;
}

#pragma once

#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>

namespace traceutil {

inline unsigned long tid_to_ulong(std::thread::id id) {
    static std::hash<std::thread::id> h;
    return static_cast<unsigned long>(h(id));
}

class TraceScope {
public:
    explicit TraceScope(const char* name)
        : _name(name), _start(std::chrono::steady_clock::now()) {
        ++depth();
        log('>', 0);
    }
    ~TraceScope() {
        auto dur = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - _start
        ).count();
        log('<', dur);
        --depth();
    }
    TraceScope(const TraceScope&) = delete;
    TraceScope& operator=(const TraceScope&) = delete;
private:
    static int& depth() {
        thread_local int d = 0;
        return d;
    }
    void log(char dir, long long us) const {
        // Minimal locking to keep lines intact across threads
        static std::mutex m;
        std::lock_guard<std::mutex> lk(m);
        for (int i = 1; i < depth(); ++i) std::fputc(' ', stderr);
        auto tid = tid_to_ulong(std::this_thread::get_id());
        if (dir == '>') {
            std::fprintf(stderr, "[%lu] %*s%c %s\n", tid, 0, "", dir, _name);
        } else {
            std::fprintf(stderr, "[%lu] %*s%c %s (%lldus)\n", tid, 0, "", dir, _name, us);
        }
    }
    const char* _name;
    std::chrono::steady_clock::time_point _start;
};

} // namespace traceutil

#define TRACE_SCOPE(name) ::traceutil::TraceScope __trace_scope_##__LINE__(name)
#define TRACE_FUNC() TRACE_SCOPE(__func__)

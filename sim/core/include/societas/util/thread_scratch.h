#pragma once
#include <cstddef>

namespace societas {

// Releases the OS thread-local cleanup slot (Windows FLS) before DLL unload.
// Call from the GDExtension terminator after worker threads have stopped.
void shutdown_thread_scratch();

namespace detail {
size_t next_thread_scratch_id();
void *thread_scratch_get(size_t id, void *(*create)(), void (*destroy)(void *));
}  // namespace detail

// Per-thread reusable scratch storage that avoids C++ non-trivial thread_local
// destructors (__cxa_thread_atexit). Under MinGW toolchains built with emulated
// TLS (emutls, e.g. MinGW-Builds GCC 15 on GitHub Actions Windows runners),
// winpthreads frees the emutls block before DLL_THREAD_DETACH runs tls_atexit.c,
// causing non-trivial thread_local destructors to read freed memory and trigger
// STATUS_HEAP_CORRUPTION (0xC0000374) when worker or runner threads exit.
template <typename T>
class ThreadScratch {
public:
    ThreadScratch() : id_(detail::next_thread_scratch_id()) {}
    ThreadScratch(const ThreadScratch &) = delete;
    ThreadScratch &operator=(const ThreadScratch &) = delete;

    T &get() const {
        return *static_cast<T *>(detail::thread_scratch_get(
            id_,
            []() -> void * { return new T(); },
            [](void *p) { delete static_cast<T *>(p); }));
    }

private:
    size_t id_;
};

}  // namespace societas

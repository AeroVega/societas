#include "societas/util/thread_scratch.h"

#include <atomic>
#include <mutex>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace societas {

namespace {

struct Entry {
    void *ptr = nullptr;
    void (*destroy)(void *) = nullptr;
};

struct ThreadTable {
    std::vector<Entry> slots;
    ~ThreadTable() {
        for (size_t i = slots.size(); i-- > 0;) {
            if (slots[i].ptr && slots[i].destroy) slots[i].destroy(slots[i].ptr);
        }
    }
};

std::atomic<size_t> g_next_id{0};

#ifdef _WIN32
std::mutex g_fls_mutex;
std::atomic<DWORD> g_fls_index{FLS_OUT_OF_INDEXES};

void WINAPI destroy_thread_table(void *p) {
    delete static_cast<ThreadTable *>(p);
}

DWORD ensure_fls_index() {
    DWORD idx = g_fls_index.load(std::memory_order_acquire);
    if (idx != FLS_OUT_OF_INDEXES) return idx;
    std::lock_guard<std::mutex> lock(g_fls_mutex);
    idx = g_fls_index.load(std::memory_order_relaxed);
    if (idx == FLS_OUT_OF_INDEXES) {
        idx = FlsAlloc(destroy_thread_table);
        g_fls_index.store(idx, std::memory_order_release);
    }
    return idx;
}

ThreadTable &current_table() {
    const DWORD idx = ensure_fls_index();
    auto *table = static_cast<ThreadTable *>(FlsGetValue(idx));
    if (!table) {
        table = new ThreadTable();
        FlsSetValue(idx, table);
    }
    return *table;
}
#else
ThreadTable &current_table() {
    thread_local ThreadTable table;
    return table;
}
#endif

}  // namespace

void shutdown_thread_scratch() {
#ifdef _WIN32
    std::lock_guard<std::mutex> lock(g_fls_mutex);
    const DWORD idx = g_fls_index.exchange(FLS_OUT_OF_INDEXES, std::memory_order_acq_rel);
    if (idx != FLS_OUT_OF_INDEXES) FlsFree(idx);
#endif
}

namespace detail {

size_t next_thread_scratch_id() {
    return g_next_id.fetch_add(1, std::memory_order_relaxed);
}

void *thread_scratch_get(size_t id, void *(*create)(), void (*destroy)(void *)) {
    ThreadTable &table = current_table();
    if (id >= table.slots.size()) table.slots.resize(id + 1);
    Entry &e = table.slots[id];
    if (!e.ptr) {
        e.ptr = create();
        e.destroy = destroy;
    }
    return e.ptr;
}

}  // namespace detail

}  // namespace societas

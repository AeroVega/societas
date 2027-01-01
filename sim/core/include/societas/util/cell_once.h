#pragma once
// A value per cell, worked out the first time it is asked for and kept, which
// any number of threads may ask for at once (Simulation Pace, path 1). The
// value must be a pure function of the cell and the state that reset() or
// forget() follow, so whichever thread works it out, it is the same value.
// reset(), clear() and forget() are for one thread, while no one reads.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#include <immintrin.h>
#endif

namespace societas {

namespace detail {
inline void cell_once_pause() {
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
    _mm_pause();
#elif defined(__aarch64__) || defined(__arm__)
    __asm__ __volatile__("yield" ::: "memory");
#endif
}
}  // namespace detail

template <class T>
class CellOnce {
public:
    CellOnce() = default;
    CellOnce(CellOnce &&) noexcept = default;
    CellOnce &operator=(CellOnce &&) noexcept = default;
    // A copy keeps what is filled (copy only while no one is filling).
    CellOnce(const CellOnce &o) { *this = o; }
    CellOnce &operator=(const CellOnce &o) {
        if (this == &o) return *this;
        reset(o.size_);
        for (size_t i = 0; i < size_; ++i)
            if (o.known(i)) {
                values_[i] = o.values_[i];
                state_[slot(i)].store(kDone, std::memory_order_relaxed);
            }
        return *this;
    }
    // Every cell empty, `n` long. (Only the marks are cleared when the size
    // stays: a value is never read before it is worked out again.)
    // Intra-4KB-page swizzle swaps cache-line and byte-offset bits so 64
    // adjacent cells map to 64 distinct cache lines inside a single TLB page.
    void reset(size_t n) {
        if (n != size_) {
            values_.assign(n, T{});
            size_ = n;
            state_len_ = (n + kPageMask) & ~kPageMask;
            state_.reset(state_len_ ? new std::atomic<uint8_t>[state_len_] : nullptr);
        }
        for (size_t i = 0; i < state_len_; ++i) state_[i].store(kEmpty, std::memory_order_relaxed);
    }
    void clear() { reset(0); }
    size_t size() const { return size_; }
    // The cell will be worked out again when next asked.
    void forget(size_t i) {
        if (i < size_) state_[slot(i)].store(kEmpty, std::memory_order_relaxed);
    }
    bool known(size_t i) const { return i < size_ && state_[slot(i)].load(std::memory_order_acquire) == kDone; }

    template <class Make>
    const T &get(size_t i, Make &&make) {
        std::atomic<uint8_t> &s = state_[slot(i)];
        uint8_t v = s.load(std::memory_order_acquire);
        if (v == kDone) return values_[i];
        if (v == kEmpty && s.compare_exchange_strong(v, kWorking, std::memory_order_acq_rel)) {
            values_[i] = make();
            s.store(kDone, std::memory_order_release);
            return values_[i];
        }
        for (int spin = 0; s.load(std::memory_order_acquire) != kDone; ++spin) {
            if (spin < 16) detail::cell_once_pause();
            else std::this_thread::yield();
        }
        return values_[i];
    }

private:
    static constexpr uint8_t kEmpty = 0, kWorking = 1, kDone = 2;
    static constexpr size_t kPageMask = 4095u;
    static size_t slot(size_t i) {
        return (i & ~kPageMask) | ((i & 63u) << 6) | ((i >> 6) & 63u);
    }
    std::vector<T> values_;
    std::unique_ptr<std::atomic<uint8_t>[]> state_;
    size_t size_ = 0;
    size_t state_len_ = 0;
};

}  // namespace societas

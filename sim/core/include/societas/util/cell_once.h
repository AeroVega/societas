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

namespace societas {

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
                state_[i].store(kDone, std::memory_order_relaxed);
            }
        return *this;
    }
    // Every cell empty, `n` long. (Only the marks are cleared when the size
    // stays: a value is never read before it is worked out again.)
    void reset(size_t n) {
        if (n != size_) {
            values_.assign(n, T{});
            state_.reset(n ? new std::atomic<uint8_t>[n] : nullptr);
            size_ = n;
        }
        for (size_t i = 0; i < n; ++i) state_[i].store(kEmpty, std::memory_order_relaxed);
    }
    void clear() { reset(0); }
    size_t size() const { return size_; }
    // The cell will be worked out again when next asked.
    void forget(size_t i) {
        if (i < size_) state_[i].store(kEmpty, std::memory_order_relaxed);
    }
    bool known(size_t i) const { return i < size_ && state_[i].load(std::memory_order_acquire) == kDone; }

    template <class Make>
    const T &get(size_t i, Make &&make) {
        std::atomic<uint8_t> &s = state_[i];
        uint8_t v = s.load(std::memory_order_acquire);
        if (v == kDone) return values_[i];
        if (v == kEmpty && s.compare_exchange_strong(v, kWorking, std::memory_order_acq_rel)) {
            values_[i] = make();
            s.store(kDone, std::memory_order_release);
            return values_[i];
        }
        while (s.load(std::memory_order_acquire) != kDone) std::this_thread::yield();
        return values_[i];
    }

private:
    static constexpr uint8_t kEmpty = 0, kWorking = 1, kDone = 2;
    std::vector<T> values_;
    std::unique_ptr<std::atomic<uint8_t>[]> state_;
    size_t size_ = 0;
};

}  // namespace societas

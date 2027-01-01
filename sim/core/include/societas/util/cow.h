#pragma once
// Copy-on-write containers for large or cold simulation data shared between
// the simulation thread and read-only snapshots.
//
// Threading contract:
// - Multiple reader threads may concurrently copy, destroy, and read const
//   references to shared instances.
// - Mutation must happen only on the owner thread. write()/mut() detach via
//   std::shared_ptr when use_count() != 1, and issue an acquire fence when
//   use_count() == 1 to pair with libstdc++/libc++ acq_rel refcount release
//   by any reader that just finished reading and dropped its copy.
#include <atomic>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace societas {

// Lazy copy-on-write box. Stays null (no heap allocation) until write() is
// called; const reads return a default-constructed static empty instance.
template <class T>
class CowBox {
public:
    CowBox() = default;
    CowBox(const CowBox &) = default;
    CowBox &operator=(const CowBox &) = default;
    CowBox(CowBox &&) noexcept = default;
    CowBox &operator=(CowBox &&) noexcept = default;

    bool has_value() const { return ptr_ != nullptr; }
    const T &read() const { return ptr_ ? *ptr_ : empty_value(); }
    const T *operator->() const { return &read(); }
    const T &operator*() const { return read(); }

    T &write() {
        if (!ptr_) {
            ptr_ = std::make_shared<T>();
        } else if (ptr_.use_count() != 1) {
            ptr_ = std::make_shared<T>(*ptr_);
        } else {
            std::atomic_thread_fence(std::memory_order_acquire);
        }
        return *ptr_;
    }

    void reset() { ptr_.reset(); }

    // Resets contents to T{} without releasing heap memory when exclusively owned.
    void clear_if_present() {
        if (!ptr_) return;
        if (ptr_.use_count() == 1) {
            std::atomic_thread_fence(std::memory_order_acquire);
            *ptr_ = T{};
        } else {
            ptr_.reset();
        }
    }

    void swap(CowBox &other) noexcept { ptr_.swap(other.ptr_); }

private:
    static const T &empty_value() {
        static const T kEmpty{};
        return kEmpty;
    }
    std::shared_ptr<T> ptr_;
};

// Copy-on-write vector. operator[] is intentionally const-only so reads on a
// mutable owner never accidentally detach; call mut() for writes.
template <class T>
class CowVector {
public:
    using value_type = T;
    using const_iterator = typename std::vector<T>::const_iterator;
    using size_type = typename std::vector<T>::size_type;

    CowVector() = default;
    CowVector(const CowVector &) = default;
    CowVector &operator=(const CowVector &) = default;
    CowVector(CowVector &&) noexcept = default;
    CowVector &operator=(CowVector &&) noexcept = default;
    CowVector &operator=(std::vector<T> &&v) {
        ptr_ = std::make_shared<std::vector<T>>(std::move(v));
        return *this;
    }

    const std::vector<T> &vec() const { return ptr_ ? *ptr_ : empty_vec(); }
    operator const std::vector<T> &() const { return vec(); }

    std::vector<T> &mut() {
        if (!ptr_) {
            ptr_ = std::make_shared<std::vector<T>>();
        } else if (ptr_.use_count() != 1) {
            ptr_ = std::make_shared<std::vector<T>>(*ptr_);
        } else {
            std::atomic_thread_fence(std::memory_order_acquire);
        }
        return *ptr_;
    }

    bool empty() const { return !ptr_ || ptr_->empty(); }
    size_t size() const { return ptr_ ? ptr_->size() : 0; }
    const T *data() const { return ptr_ ? ptr_->data() : nullptr; }
    const T &operator[](size_t i) const { return (*ptr_)[i]; }
    const T &front() const { return ptr_->front(); }
    const T &back() const { return ptr_->back(); }
    const_iterator begin() const { return vec().begin(); }
    const_iterator end() const { return vec().end(); }
    const_iterator cbegin() const { return vec().cbegin(); }
    const_iterator cend() const { return vec().cend(); }

    void clear() {
        if (!ptr_) return;
        if (ptr_.use_count() == 1) {
            std::atomic_thread_fence(std::memory_order_acquire);
            ptr_->clear();
        } else {
            ptr_.reset();
        }
    }
    void reserve(size_t n) { mut().reserve(n); }
    void resize(size_t n) { mut().resize(n); }
    void resize(size_t n, const T &value) { mut().resize(n, value); }
    void assign(size_t n, const T &value) {
        if (ptr_ && ptr_.use_count() == 1) {
            std::atomic_thread_fence(std::memory_order_acquire);
            ptr_->assign(n, value);
        } else {
            auto next = std::make_shared<std::vector<T>>(n, value);
            ptr_ = std::move(next);
        }
    }
    void push_back(const T &v) { mut().push_back(v); }
    void push_back(T &&v) { mut().push_back(std::move(v)); }
    template <class... Args>
    T &emplace_back(Args &&...args) { return mut().emplace_back(std::forward<Args>(args)...); }
    void pop_back() { mut().pop_back(); }
    void swap(CowVector &other) noexcept { ptr_.swap(other.ptr_); }
    bool operator==(const CowVector &other) const { return ptr_ == other.ptr_ || vec() == other.vec(); }
    bool operator!=(const CowVector &other) const { return !(*this == other); }

private:
    static const std::vector<T> &empty_vec() {
        static const std::vector<T> kEmpty{};
        return kEmpty;
    }
    std::shared_ptr<std::vector<T>> ptr_;
};

// Wrapper for derived, lazily-rebuilt caches inside copyable state structs:
// copying resets the cache to T{} (avoiding multi-megabyte snapshot copies),
// while moving transfers it intact.
template <class T>
struct SkipOnCopy {
    T value{};
    SkipOnCopy() = default;
    SkipOnCopy(const SkipOnCopy &) {}
    SkipOnCopy &operator=(const SkipOnCopy &) {
        value = T{};
        return *this;
    }
    SkipOnCopy(SkipOnCopy &&) noexcept = default;
    SkipOnCopy &operator=(SkipOnCopy &&) noexcept = default;
};

}  // namespace societas

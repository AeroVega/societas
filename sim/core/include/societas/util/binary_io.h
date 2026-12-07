#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace societas {

// Little-endian binary writer and bounds-checked reader for save files.
// Every read reports failure instead of reading past the end, so a
// truncated or corrupt file fails cleanly.
class ByteWriter {
public:
    template <typename T>
    void put(T v) {
        static_assert(std::is_trivially_copyable<T>::value, "plain data only");
        const auto *p = reinterpret_cast<const uint8_t *>(&v);
        bytes_.insert(bytes_.end(), p, p + sizeof(T));
    }
    void put_string(const std::string &s) {
        put<uint32_t>(static_cast<uint32_t>(s.size()));
        bytes_.insert(bytes_.end(), s.begin(), s.end());
    }
    template <typename T>
    void put_array(const std::vector<T> &v) {
        put<uint64_t>(v.size());
        const auto *p = reinterpret_cast<const uint8_t *>(v.data());
        bytes_.insert(bytes_.end(), p, p + v.size() * sizeof(T));
    }
    void put_raw(const void *data, size_t size) {
        const auto *p = static_cast<const uint8_t *>(data);
        bytes_.insert(bytes_.end(), p, p + size);
    }
    std::vector<uint8_t> &bytes() { return bytes_; }

private:
    std::vector<uint8_t> bytes_;
};

class ByteReader {
public:
    ByteReader(const uint8_t *data, size_t size) : data_(data), size_(size) {}

    template <typename T>
    bool get(T &v) {
        if (pos_ + sizeof(T) > size_) return fail();
        std::memcpy(&v, data_ + pos_, sizeof(T));
        pos_ += sizeof(T);
        return true;
    }
    bool get_string(std::string &s, size_t max_size = 1 << 20) {
        uint32_t n = 0;
        if (!get(n) || n > max_size || n > remaining()) return fail();
        s.assign(reinterpret_cast<const char *>(data_ + pos_), n);
        pos_ += n;
        return true;
    }
    template <typename T>
    bool get_array(std::vector<T> &v, size_t max_count) {
        uint64_t n = 0;
        if (!get(n) || n > max_count || n > remaining() / sizeof(T)) return fail();
        v.resize(static_cast<size_t>(n));
        if (n > 0) std::memcpy(v.data(), data_ + pos_, static_cast<size_t>(n) * sizeof(T));  // (no copy from nothing)
        pos_ += static_cast<size_t>(n) * sizeof(T);
        return true;
    }
    bool get_raw(void *out, size_t size) {
        if (size > remaining()) return fail();
        std::memcpy(out, data_ + pos_, size);
        pos_ += size;
        return true;
    }
    bool ok() const { return ok_; }
    bool at_end() const { return pos_ == size_; }
    size_t remaining() const { return size_ - pos_; }

private:
    bool fail() {
        ok_ = false;
        return false;
    }
    const uint8_t *data_;
    size_t size_;
    size_t pos_ = 0;
    bool ok_ = true;
};

// FNV-1a over raw bytes, for state fingerprints.
inline void fnv1a(uint64_t &h, const void *data, size_t size) {
    const auto *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i) {
        h ^= p[i];
        h *= 0x100000001B3ull;
    }
}
constexpr uint64_t kFnvOffset = 0xCBF29CE484222325ull;

}  // namespace societas

#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "societas/util/binary_io.h"

namespace societas {

// A short record of the atmosphere and climate over the last stretch of
// simulated time, for the history graph. One sample every kTicksPerSample
// ticks while time runs, so the graph spans about the same stretch of real
// time at every speed: 512 samples of 4 ticks at 30 Hz is about 68 seconds,
// which is 6.8 million years at 100,000 years per second.
struct HistorySample {
    double time_years = 0.0;
    double co2_bar = 0.0;
    double total_bar = 0.0;
    double mean_temperature_c = 0.0;  // global annual mean
};

class History {
public:
    static constexpr size_t kCapacity = 512;
    static constexpr uint64_t kTicksPerSample = 4;

    void clear() { samples_.clear(); }
    void push(const HistorySample &s) {
        if (samples_.size() >= kCapacity) samples_.erase(samples_.begin());
        samples_.push_back(s);
    }
    // Oldest first.
    const std::vector<HistorySample> &samples() const { return samples_; }

    void hash(uint64_t &h) const { fnv1a(h, samples_.data(), samples_.size() * sizeof(HistorySample)); }
    void save(ByteWriter &w) const { w.put_array(samples_); }
    bool load(ByteReader &r) {
        std::vector<HistorySample> tmp;
        if (!r.get_array(tmp, kCapacity)) return false;
        for (const HistorySample &s : tmp)
            if (!std::isfinite(s.time_years) || !std::isfinite(s.co2_bar) || !std::isfinite(s.total_bar) ||
                !std::isfinite(s.mean_temperature_c))
                return false;
        samples_ = std::move(tmp);
        return true;
    }

private:
    std::vector<HistorySample> samples_;
};

}  // namespace societas

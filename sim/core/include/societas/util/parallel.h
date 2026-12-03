#pragma once
#include <algorithm>
#include <functional>
#include <thread>
#include <vector>

namespace societas {

// Runs fn(begin, end) over [0, n) in up to `threads` contiguous chunks of at
// least about min_chunk items. Each chunk writes only its own range, so
// results never depend on scheduling.
inline void parallel_for(int n, int threads, const std::function<void(int, int)> &fn, int min_chunk = 4096) {
    threads = std::max(1, std::min(threads, n / min_chunk + 1));
    if (threads == 1) {
        fn(0, n);
        return;
    }
    std::vector<std::thread> pool;
    const int chunk = (n + threads - 1) / threads;
    for (int t = 0; t < threads; ++t) {
        const int b = t * chunk, e = std::min(n, b + chunk);
        if (b < e) pool.emplace_back(fn, b, e);
    }
    for (auto &th : pool) th.join();
}

}  // namespace societas

#include "timing.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "doctest/doctest.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
// Processor time in ms: idle, all of it (idle too), and this process's own.
void processor_times(double &idle, double &all, double &own) {
    idle = all = own = 0.0;
#ifdef _WIN32
    const auto ms = [](const FILETIME &t) {
        return static_cast<double>((static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 1e4;
    };
    FILETIME i, k, u, made, ended;
    if (!GetSystemTimes(&i, &k, &u)) return;
    idle = ms(i);
    all = ms(k) + ms(u);  // the kernel's time includes the idle time
    if (GetProcessTimes(GetCurrentProcess(), &made, &ended, &k, &u)) own = ms(k) + ms(u);
#endif
}
}  // namespace

OthersLoad::OthersLoad() { processor_times(idle_, all_, own_); }

double OthersLoad::share() const {
    double idle, all, own;
    processor_times(idle, all, own);
    if (all <= all_) return 0.0;
    return std::max(0.0, ((all - all_) - (idle - idle_) - (own - own_)) / (all - all_));
}

void check_time(const char *what, double ms, double limit_ms, const OthersLoad &others) {
    const double busy = others.share();
    std::printf("TIMED %s: %.1f ms, limit %.0f ms, other programs used %.0f%% of the processor\n", what, ms, limit_ms, 100.0 * busy);
    const char *strict = std::getenv("SOCIETAS_STRICT_PERF");
    if (ms >= limit_ms && busy > kBusyShare && !std::getenv("CI") && !(strict && strict[0] == '1')) {
        std::printf("INCONCLUSIVE %s: over its limit on a busy machine\n", what);
        return;
    }
    INFO(what);
    CHECK(ms < limit_ms);
}

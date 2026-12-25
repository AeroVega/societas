// For the "timed" tests: a time over its limit fails only if the machine was free to run it.
#pragma once

// The share of the whole processor (0 to 1) that other processes used since this was made.
// Always 0 where it can't be measured (not Windows), so that the limits hold there.
class OthersLoad {
public:
    OthersLoad();
    double share() const;

private:
    double idle_ = 0.0, all_ = 0.0, own_ = 0.0;
};

// Checks that `ms` is under `limit_ms`. Over it while other processes used more than kBusyShare
// of the processor, the check is reported as INCONCLUSIVE and does not fail: rerun it on a
// quiet machine. On CI, and with SOCIETAS_STRICT_PERF=1, it always fails.
constexpr double kBusyShare = 0.5;  // measured: with up to half in use elsewhere, the ticks take their usual time
void check_time(const char *what, double ms, double limit_ms, const OthersLoad &others);

#pragma once
// Opt-in Laconia experiment. Only the core steps are inside the CPU clock.
#include "societas/sim/carved.h"
#include "societas/sim/simulation.h"
#include "societas/util/parallel.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <windows.h>
#include <psapi.h>

using namespace societas;

static double cpu() {
    FILETIME start, end, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &start, &end, &kernel, &user)) std::exit(3);
    auto ticks = [](FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return (ticks(kernel) + ticks(user)) * 1e-7;
}

static double peak() {
    PROCESS_MEMORY_COUNTERS m{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof(m))) std::exit(3);
    return m.PeakWorkingSetSize / 1048576.;
}

static std::vector<uint8_t> read_bytes(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// An accidental output path must never truncate a checkpoint or player save.
static bool write_new(const std::string &path, const std::vector<uint8_t> &data) {
    if (data.size() > MAXDWORD) return false;
    HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        std::fprintf(stderr, "cannot create new output %s (Windows error %lu)\n", path.c_str(), GetLastError());
        return false;
    }
    DWORD written = 0;
    const bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    return CloseHandle(file) && ok && written == data.size();
}

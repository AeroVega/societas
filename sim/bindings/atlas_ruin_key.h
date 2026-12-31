#pragma once
// Pure C++ historical identity and resolver for Society::marks (ruins).
// Kept free of Godot headers so native tests exercise the exact production code.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "societas/sim/peoples.h"

namespace societas_bindings {

inline std::string atlas_ruin_key(const societas::Mark &m) {
    // Derive a deterministic key solely from immutable Mark fields (excludes
    // mutable later_years/later_people and myth so the key survives age_marks).
    double yr = (m.years == 0.0) ? 0.0 : m.years;
    uint64_t yr_bits = 0;
    std::memcpy(&yr_bits, &yr, sizeof(yr_bits));
    uint64_t h = 14695981039346656037ull;
    auto mix_bytes = [&](const void *p, size_t n) {
        const auto *bytes = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= bytes[i];
            h *= 1099511628211ull;
        }
    };
    const int32_t cause = static_cast<int32_t>(m.cause);
    const uint8_t burned = m.burned ? 1u : 0u;
    mix_bytes(&cause, sizeof(cause));
    mix_bytes(&burned, sizeof(burned));
    mix_bytes(&m.material, sizeof(m.material));
    mix_bytes(&m.homes, sizeof(m.homes));
    mix_bytes(&m.level, sizeof(m.level));
    mix_bytes(m.clue.data(), m.clue.size());
    char buf[128];
    std::snprintf(buf, sizeof(buf), "ruin:%d:%016llx:%d:%d:%d:%d:%08x",
                  m.cell, static_cast<unsigned long long>(yr_bits),
                  static_cast<int>(m.kind), m.people, m.group, m.record,
                  static_cast<unsigned int>((h ^ (h >> 32)) & 0xffffffffu));
    return std::string(buf);
}

// Returns the unique index in `marks` matching `key`, or `marks.size()` when
// missing or ambiguous (more than one mark shares the key).
inline size_t atlas_resolve_ruin_index(const std::vector<societas::Mark> &marks, const std::string &key) {
    if (key.empty()) return marks.size();
    size_t found = marks.size();
    for (size_t i = 0; i < marks.size(); ++i) {
        if (atlas_ruin_key(marks[i]) == key) {
            if (found < marks.size()) return marks.size();  // ambiguous: reject rather than select first
            found = i;
        }
    }
    return found;
}

}  // namespace societas_bindings

#pragma once
#include <cstdio>
#include <cstdlib>

// The core is built without C++ exceptions (godot-cpp disables them). Broken
// internal invariants abort with a message; recoverable errors (bad save
// files, bad input) are reported through return values instead.
#define SOCIETAS_CHECK(cond, msg)                                                         \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "societas: check failed: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            std::abort();                                                                 \
        }                                                                                 \
    } while (0)

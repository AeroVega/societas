#pragma once
namespace probe {
extern bool slack;
extern bool indexed;
extern bool shadow;
struct Counts {
    int looks = 0, failed = 0, smaller = 0, both = 0, willing = 0, distant = 0, sea = 0;
};
extern Counts counts;
void phase(const char *name);
}

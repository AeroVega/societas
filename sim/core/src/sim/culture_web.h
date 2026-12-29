#pragma once
// The technology web as tables: what each thing a village can know needs, the
// routes to it, where it is worth doing and the words for it. The data is
// sim/core/data/technology.toml, checked and written out by tools/webgen.py at
// every build. The rules that read it are in culture.cpp; the design is
// docs/technology-web.md. Not a public header.
#include "societas/sim/culture.h"

namespace societas::web {

using culture::Against;

struct Weight {
    int what;        // a Signal, or a means
    float weight;    // what it counts for, or the level a means is given at
};
// One alternative: a means at a level (what >= 0), or an entry known (-1 - its number).
struct Either {
    int what;
    float level;
};
struct Need {
    int n;
    Either any[4];
};
struct Route {
    const char *by;  // how it came about, for the record
    int needs_n;
    Need needs[4];
    int push_n;
    Weight push[4];
};
struct Entry {
    const char *id;  // its name in saves: never change one
    const char *name, *short_name, *does, *verb, *works_name, *fits, *said;
    const char *lapse[4];  // why it went: the land, a material, accord, hands
    int grade, carry;
    float hands;
    float saves;     // how much more a farmer's work feeds with it, which frees hands for crafts
    bool works;      // built into the place: it stays behind when people move
    bool roams;      // bands and camps come to it too, not only villages
    int needs_n;
    Need needs[4];
    int routes_n;
    Route routes[4];
    int gives_n;
    Weight gives[4];
    int uses_n;
    Weight uses[4];
    int asks_n;
    int asks[4];
};
struct SignalInfo {
    Against lack;       // which reason it is when this is missing
    const char *words;
};

#include "societas_web.inc"

static_assert(kEntries == culture::kPractices, "technology.toml and culture::Practice list the same things, in the same order");

}  // namespace societas::web

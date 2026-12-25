#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace societas {

class ByteReader;
class ByteWriter;
class SocietyWorld;
struct Society;

namespace challenges {

struct Terms {
    const char *title;
    const char *condition;
    int seasons;
    int goal;
};

struct Offer {
    int32_t id = -1, rule = -1;
    int32_t a = -1, b = -1, route = -1, cell = -1;
    int32_t people_a = -1, people_b = -1;
    int32_t baseline = 0;
    int64_t expires = 0;
    double mana = 0.0;
    int32_t acumen = 0;
    std::string target;

    const Terms &terms() const;
    bool witness() const;
    bool fixed_observation() const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, const Society &s, int cells);
};

// The places an offer is about as they stand now, in words: what its condition would be counted from.
std::string standing(const Society &s, const Offer &o);

struct Board {
    enum WitnessEvent { Hearth, Lesson, Arrival, Flood, Fair };
    std::vector<Offer> offers;
    Offer active, last;
    int32_t next_id = 0, origin = -1, hits = 0, elapsed = 0;
    bool kept = false;
    int64_t refresh_at = 0;
    int32_t observed_cell = -1;

    bool available(const Society &s, int32_t id) const;
    void accept(Society &s, SocietyWorld &world, int32_t id, double now);
    void note_spending();
    void note_landfall(int32_t parent, int32_t home, bool first);
    void note_new_home(int32_t parent, int32_t home);
    void witness_event(WitnessEvent event, int32_t group, int cell, SocietyWorld &world,
                       int32_t source = -1, bool first = false);
    bool watches_first_ship(int32_t group) const;
    void refresh(const Society &s, SocietyWorld &world);
    void season(Society &s, SocietyWorld &world, double now);
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, const Society &s, int cells);
};

}  // namespace challenges
}  // namespace societas

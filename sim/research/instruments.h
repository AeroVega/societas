#pragma once
// What the research runner measures of a history, for the campaign's report (docs/research-station.md,
// "Measurements"). It only reads: the simulation runs the same with and without it, state hash included
// (sim/tests/sim/research_instruments_test.cpp). Everything it reports is worked out from the years up to
// the sample it was asked for, so a run cut short gives the same figures as a whole one up to that year.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "societas/sim/society.h"

namespace societas::research {

// How a landmass can be reached, whether or not anyone went: the widest stretch of water that has to be
// crossed on the way from the first people's own land, going by way of any land people could live on.
enum class Reach : uint8_t { Home = 0, Strait = 1, NearShore = 2, Ocean = 3 };
constexpr int kReaches = 4;
constexpr double kStraitKm = 100.0;          // a strait: seen across, or a day's paddling
constexpr double kNearKm = culture::kNearShoreKm;  // the engine's own limit for land that shows its signs
constexpr double kHabitablePerKm2 = 0.04;    // land that feeds this many (30 on a full-resolution cell: the least a founding asks)
constexpr double kRegionHabitable = 0.25;    // a region counts if this share of it is habitable
constexpr double kLandmassKm2 = 10000.0;     // and a landmass, with this much habitable land

struct Landmass {
    Reach reach = Reach::Ocean;
    int32_t cluster = -1;        // landmasses joined by chains of straits share one (the home's: Home and Strait)
    double gap_km = -1.0;        // the widest water on the way (-1: beyond kNearKm)
    double habitable_km2 = 0.0;  // by any way of life
    double forager_km2 = 0.0;    // by gathering alone
    double first_year = -1.0;    // lived on since, by anyone (-1: never)
    double first_settled_year = -1.0;  // a settled place has stood on it since (-1: never): an established foothold
    bool counts() const { return habitable_km2 >= kLandmassKm2; }
};

struct Region {  // about 220 km across, whatever the world's resolution (SocietyWorld::region_of)
    int32_t id = -1;
    Reach reach = Reach::Ocean;
    double habitable_km2 = 0.0, forager_km2 = 0.0;
    bool counts = false, forager_counts = false;
    double first_year = -1.0;
    int32_t stands_on = -1;  // the landmass holding most of its habitable land of its own reach
};

// The land as the first people find it.
struct Survey {
    std::vector<Landmass> landmasses;         // by SocietyWorld::landmass
    std::vector<Region> regions;              // those with habitable land
    std::vector<int32_t> region_index;        // by region: where in `regions`, or -1
    std::vector<std::array<double, 3>> gaps;  // {landmass, landmass, km of water}, within kNearKm, a < b
    double water_between(int32_t a, int32_t b) const;  // -1: more than kNearKm
    // The theoretical frontier with footholds in these clusters (a flag each): within reach of the homeland
    // as ever, or standing on a landmass that straits join to a foothold. It asks nothing of anyone's boats.
    bool open(const Region &r, const std::vector<uint8_t> &clusters) const;
    bool open(const Landmass &l, const std::vector<uint8_t> &clusters) const;
    int clusters = 0;
};
Survey survey_land(const SocietyWorld &world, int home_cell);

// Where a chain from the ground to a craft first breaks, for one settled place.
enum class Broken : uint8_t {
    InUse = 0,
    NoBed,        // nothing within a day's digging, and nobody they are linked to digs any
    NoShipment,   // somebody along their trade links digs it; none came last year
    Buried,       // it lies in reach, too deep for them
    Unfound,      // in reach, and not yet found
    Spent,        // found, and worked out
    Undug,        // found, and nobody dug any last year
    Trickle,      // some came or was dug: less than a smith needs
    NoKnowledge,  // enough of it, and nobody knows the craft
    Land, Material, Accord, Hands, Rests,  // they know the craft and don't use it: the engine's own reason
};
constexpr int kBroken = 14;
const char *broken_name(Broken b);

struct Metal {
    int good;
    int practice;  // -1: burned as it comes (coal)
    const char *name;
};
extern const std::array<Metal, 3> kMetals;  // copper, iron, coal

class Instruments {
public:
    Instruments(const Society &s, const SocietyWorld &world);
    // After every step of the clock, however far it went; `year` counts from the first people.
    void observe(const Society &s, const SocietyWorld &world, double year);
    // The figures at this moment, as JSON members: "exploration":{...}. Call after observe().
    std::string exploration(const Society &s, const SocietyWorld &world, double year) const;
    std::string subsistence(const Society &s, const SocietyWorld &world, double year) const;
    std::string cultures(const Society &s, const SocietyWorld &world, double year) const;
    std::string supply(const Society &s, const SocietyWorld &world);
    std::string health(const Society &s, const SocietyWorld &world) const;
    // The theoretical frontier, static and as footholds open it, beside what is inhabited (version 3). A foothold
    // here is any landmass with a living group on it, a band or camp included: present now, or lived on ever.
    std::string expansion(const Society &s, const SocietyWorld &world) const;
    // The footholds a settled place holds, and the frontier they open (version 4): a band or a camp that visits a
    // landmass opens none of the land beyond its water. Its own section, requested as "established".
    std::string adoption(const SocietyWorld &world) const;
    std::string established(const Society &s, const SocietyWorld &world) const;
    // How people move, settle and part (version 6), from the world's own ledger (sim/mobility.h).
    std::string mobility(const Society &s, const SocietyWorld &world) const;
    // Who founded what from where, and how long each region was lived in, as a JSON object (version 6).
    std::string journeys(const SocietyWorld &world) const;
    // What a screening campaign adds to the history, as a JSON object (version 3).
    std::string screening(const SocietyWorld &world) const;
    // The history so far: milestones, practices, landmasses and the map, as a JSON object.
    std::string history(const Society &s, const SocietyWorld &world) const;

    // For the tests, and used by the figures above.
    const Survey &land() const { return survey_; }
    Broken broken_link(const Society &s, const SocietyWorld &world, const Group &g, const Metal &m, bool linked_digger) const;
    double milestone(const std::string &name) const;  // the year, or -1
    struct Counts {
        int daughters = 0, pioneers = 0, daughters_mobile = 0;  // founded within the engine's split reach, and farther
        int moves = 0, cache_returns = 0, camp_moves = 0;
        std::array<int, 3> crossings{};     // by the water crossed: strait, near shore, ocean
        int crossings_before_sail = 0;      // by people who had not learned to sail
        int ended = 0;                      // places and bands that are gone
        int settled = 0, unsettled = 0;     // bands and camps that became villages, and back
        int to_farming = 0, from_farming = 0;
        int record_gaps = 0;                // entries of the Record lost before they were read
    };
    const Counts &counts() const { return counts_; }

private:
    struct Seen {
        int32_t id, cell, landmass;
        Home home;
        Way way;
    };
    struct Milestone {
        const char *name;
        double year = -1.0;
    };
    struct Craft {  // by practice
        double known = -1.0, used = -1.0, tenth = -1.0, half = -1.0;
        std::array<int, culture::kLastAnnalKind + 1> annals{};
    };
    const Seen *seen(int32_t id) const;
    void reached(const char *name, double year, bool now);

    Survey survey_;
    std::vector<Seen> seen_;
    std::vector<Milestone> milestones_;
    std::array<Craft, culture::kPractices> crafts_{};
    Counts counts_;
    std::vector<float> founding_km_;
    struct Founding {
        float year, km;
        int32_t from, to;  // cells
        bool by_mobile;    // its parent was a band or a camp at the last yearly look
    };
    static constexpr size_t kFoundings = 4000;
    std::vector<Founding> foundings_;
    int foundings_told_ = 0;
    std::vector<float> sowing_;  // what a place's fields could feed over its people, at the first look after it sowed
    double first_plot_ = -1, partial_ = -1, majority_ = -1, homeland_ = -1, global_ = -1;
    double mobile_years_ = 0, mixed_years_ = 0, gardens_ = 0, mixed_ = 0, settled_wild_ = 0;
    double farm_tenth_ = -1.0, farm_nine_tenths_ = -1.0;  // the years that share of all people farmed
    double births_ = 0.0, deaths_ = 0.0, scored_ = -1.0, last_people_ = 0.0, worst_fall_ = 0.0;
    int years_falling_ = 0, years_scored_ = 0;
    double last_new_region_ = 0.0;
    int32_t home_mass_ = -1;
    int32_t last_record_ = -1;
    size_t annals_read_ = 0;
    std::array<std::vector<int32_t>, 3> beds_;  // the cells of each metal's beds, once looked for
    bool beds_read_ = false;
};

}  // namespace societas::research

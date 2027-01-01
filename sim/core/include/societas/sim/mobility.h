#pragma once
// Research only (docs/sprints/before-the-village.md): two opt-in rules for people who have no village yet, and the
// ledger that watches how people move and settle under any rules. The game sets neither rule. None of this is saved
// or hashed; what follows from it (where people live, their stores) is.
//
// Rounds: a band keeps the camps it has built in mind, comes back to them, and builds a village only where a year of
//   staying beats a year of moving on. Fission: a band or a camp can send a daughter band out itself.
//
// Both weigh land by what people can walk to from a camp, not by the cell: a cell is 112 km across at level 6 and
// 28 km at level 8, and a camp's range is the same size in both. They change decisions only. What a group really
// gathers is still the engine's survival_gather over its cell.
#include <array>
#include <cstdint>
#include <vector>

namespace societas {

namespace mobility {

// A forager's day reaches about 10 km out and back; what can be brought home falls to nothing at that edge, so a camp
// takes a third of the wild food of the disc. Herds walk home themselves.
constexpr double kDayKm = 10.0;
constexpr double kDiscKm2 = 3.14159265358979 * kDayKm * kDayKm;
constexpr double kWildKm2 = kDiscKm2 / 3.0;
constexpr double kHerdKm2 = kDiscKm2;
// Fish come to the camp, and boats and shore paths carry them: one camp works the waters of one cell of the game's own
// planet (level 8, about 700 km2), the ground the engine's fishing rule was balanced on.
constexpr double kWaterKm2 = 700.0;
// Ground nobody has camped on for a year still holds the year's growth. A place lived in all year gives each season
// only that season's.
constexpr double kFreshSeasons = 4.0;
constexpr double kMoveDays = 2.0;           // to strike a camp, walk and pitch the next: lost to gathering
constexpr double kDaysInSeason = 365.0 / 4.0;
constexpr int kMostCamps = 4;               // camps a season: a yearly round of up to 16 ranges, about 5,000 km2
constexpr double kLeanRain = 0.75;          // the lean year a village must also come through
constexpr double kLeanWarmC = -1.0;
constexpr double kLeastRainMm = 300.0;      // rain a year, in that lean year, that keeps springs and pools (or a river or lake)
constexpr double kShelterWorth = 0.27;      // years of food that a full measure of building is worth: survival_moves' own weight
constexpr double kRound = 12.0;             // days' travel to look for a site: survival_moves' own
constexpr int kKnownCamps = 4;
constexpr double kCampKeeps = 0.8;          // of an empty camp's building still standing after a year
constexpr double kCampGone = 0.02;
constexpr double kEasyCamps = 3.0;          // camps a season without strain: a move a month
constexpr double kAsGood = 1.1;             // land that asks at most a tenth more moving than their own is as good
constexpr double kDaughterShare = 0.4;
constexpr double kLeastBand = 25.0;         // people in each half
constexpr double kLookAgain = 5.0;          // years after finding no land

// What a group without a village decided, or what its year looked like when it built one.
enum class Choice : uint8_t {
    None = 0,
    Food,         // settle: the wild food and water here carry them through a lean year, and moving gains nothing
    KnownFields,  // settle: they hold a crop that this ground would feed them by
    Packed,       // settle: their round no longer feeds them, and a crop grows here that would
    Dry,          // move: no water to count on in a lean year
    LeanSeason,   // move: staying would leave them hungry within an ordinary year
    LeanYear,     // move: only a lean year would
    Better,       // move: they could stay, and do better moving
    NoGround,     // move: their round no longer feeds them, and nothing here would either
};
constexpr int kChoices = 9;
constexpr bool settles(Choice c) { return c >= Choice::Food && c <= Choice::Packed; }

// Why a mobile group sent no daughter band out at a yearly look, or did.
enum class Part : uint8_t {
    Few = 0,      // too few for two bands
    Cooling,      // parted in the last ten years, or found no land in the last five
    Unready,      // hungry, or without food for the way
    Unreachable,  // no other ground to live on within reach on foot
    Taken,        // some, all of it lived on (or, once people sow, too close to others: survival_moves' own rule)
    Poor,         // free ground, too poor for a band
    NoBetter,     // free ground that would feed a band, but no better than here, and they can wait
    Opportunity,  // parted: land as good as theirs lies open
    Pressure,     // parted: their round is too long
};
constexpr int kParts = 9;

struct KnownCamp {
    int32_t cell = -1;
    double work = 0.0;
    double left = 0.0;  // the year they left it
    bool wintered = false;
    double used = 0.0;  // ranges of its ground camped on in the last year
};

// A group's own memory. Forgotten at load and never written.
struct Rounds {
    std::array<KnownCamp, kKnownCamps> camps{};
    Choice choice = Choice::None;
    bool returned = false;  // this camp is one they came back to
    double used = 0.0;      // ranges of this cell camped on in the last year: no longer fresh
    double look_years = -1e9;
    double parted_years = -1e9;  // when it last parted, or was parted: the first bands never have
    const KnownCamp *at(int32_t cell) const {
        for (const KnownCamp &c : camps)
            if (c.cell == cell && cell >= 0) return &c;
        return nullptr;
    }
};

// Counted while `on`. It reads the society after each season and changes nothing.
struct Ledger {
    bool on = false;
    std::array<double, 4> people_years{};  // by home: bands, new camps, camps come back to, villages
    std::array<int32_t, kChoices> settled{};       // villages built, by what weighing the year said then
    std::array<int32_t, kChoices> weighed{};       // camps' yearly looks
    std::array<int32_t, kParts> parted{};
    int32_t moves = 0, returns = 0, sea_blocked = 0, sea_parted = 0;
    double provisions = 0.0;               // person-years of food daughter bands ate on the way
    std::vector<int32_t> daughters;        // ids of the bands parted, in order
    struct Visit {
        int32_t seasons = 0, run = 0, longest = 0, arrivals = 0;
        bool here = false;
    };
    std::vector<Visit> visits;             // by region
};

}  // namespace mobility

}  // namespace societas

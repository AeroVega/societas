#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/climate/climate.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/fine_relief.h"
#include "societas/sim/landforms.h"
#include "societas/sim/modes.h"
#include "societas/util/binary_io.h"

namespace societas {

struct TectonicState;
struct TectonicField;

// What the worldbuilder and the planet's own geology have made of it
// (Reimagine Part One): the ground below a cell's size, volcanoes and how far
// they have grown, the marks lava and impacts left, the natural endowment
// placed before life, temporary weather over a region, dust in the sky, and
// the story of it all. Saved with the world, from version 53, in both parts.

// A volcano that has a mountain of its own. The plates' volcanoes grow them
// while time runs; the player can raise one anywhere.
struct VolcanoSite {
    int32_t id = 0;
    VolcanoShape shape;
    int32_t source = 0;          // VolcanoSource
    double built = 0.0;          // the share of its lava that is out, 0 to 1
    double span_years = 1.0e6;   // the time it takes to build
    double start_years = 0.0;
    double quiet_years = -1.0;   // when it last erupted, once it has gone quiet (-1: active)
    double due = 0.0;            // built, but not yet laid on the ground
    bool active() const { return quiet_years < 0.0; }
};
enum class VolcanoSource : int32_t { Player = 0, Arc = 1, Rift = 2, Hotspot = 3, Province = 4 };
constexpr int32_t kLastVolcanoSource = 4;

// A body that struck, and the crater it left.
struct ImpactScar {
    int32_t id = 0;
    Vec3 at{0.0, 0.0, 1.0};
    Impactor body;
    double years = 0.0;
    double crater_km = 0.0, depth_m = 0.0, stretch = 1.0;
    int32_t severity = 0;
    bool moon = false;           // the giant impact that made the moon
};

// A natural resource placed or taken away before life (sim/modes.h, ResourceKind).
struct Endowment {
    int32_t id = 0;
    ResourceKind kind = ResourceKind::Deposit;
    int32_t good = -1;
    bool add = true;
    Vec3 at{0.0, 0.0, 1.0};
    double radius_km = 60.0;
    double amount = 0.0;
};
// The kinds that belong to a planet before life: rock, salt and soil, and the
// conditions a wild kind will find. Forests, game, fish and goods come later.
constexpr bool endowment_kind(ResourceKind k) {
    return k == ResourceKind::Deposit || k == ResourceKind::Salt || k == ResourceKind::Soil || k == ResourceKind::Wild;
}

enum class InfluenceKind : int32_t { Warmer = 0, Cooler = 1, Wetter = 2, Drier = 3 };
constexpr int32_t kLastInfluenceKind = 3;
// A temporary push on one region's climate. It fades, and the climate goes
// back to what the planet's own physics make of the place.
struct Influence {
    int32_t id = 0;
    InfluenceKind kind = InfluenceKind::Warmer;
    Vec3 at{0.0, 0.0, 1.0};
    double radius_km = 800.0;
    double strength = 1.0;       // 0 to 1
    double start_years = 0.0;
    double fade_years = 1.0e6;   // e-folding time
    double share(double now) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// A moment of the planet's natural history that the player can look back on.
enum class StoryKind : int32_t {
    Impact = 0, Moon = 1, Volcano = 2, VolcanoQuiet = 3, VolcanicAge = 4, AgeEnded = 5,
    River = 6, Strait = 7, LandBridge = 8, Basin = 9, Water = 10, Plates = 11, Ice = 12, Life = 13,
};
constexpr int32_t kLastStoryKind = 13;
struct StoryEntry {
    int32_t id = 0;
    double years = 0.0;
    StoryKind kind = StoryKind::Impact;
    Vec3 at{0.0, 0.0, 1.0};
    bool placed = true;          // `at` means something
    std::string title, text;
};

struct Craft {
    // Which natural processes run. 0: worlds from before version 53, whose
    // volcanoes stay points on the map. 1: volcanoes build their mountains,
    // and weather wears small shapes down.
    static constexpr int32_t kLatestRules = 1;
    int32_t rules = kLatestRules;
    int32_t next_id = 1;

    std::shared_ptr<const FineRelief> fine = std::make_shared<FineRelief>();
    std::vector<VolcanoSite> volcanoes;
    std::vector<ImpactScar> scars;
    std::vector<Endowment> endowments;
    std::vector<Influence> influences;
    std::vector<StoryEntry> story;
    // The courses cut with the River tool: each a cell and the neighbour its water takes, followed
    // wherever that neighbour still lies lower (hydrology/drainage.h, with_guides).
    std::vector<Diversion> guides;

    // Per display cell, 0 to 255; empty while nothing has marked the ground.
    std::vector<uint8_t> lava;    // how much of the cell's ground is lava rock
    std::vector<uint8_t> fresh;   // how young that lava is (255: just cooled)
    std::vector<uint8_t> ejecta;  // bright rock thrown out by impacts
    // The ground's own colour, as the player set it: above 0 paler (it throws
    // back sunlight), below 0 darker, in units of 0.002 of albedo.
    std::vector<int8_t> pale;

    double dust_wm2 = 0.0;        // sunlight lost to dust, soot and sulfur in the sky (below 0)
    double worn_years = 0.0;      // when weather last wore the small shapes down

    static constexpr size_t kMaxVolcanoes = 400, kMaxScars = 256, kMaxEndowments = 400, kMaxInfluences = 24, kMaxStory = 200, kMaxGuides = 8192;

    void save(ByteWriter &w) const;
    bool load(ByteReader &r, size_t cells);
    void hash(uint64_t &h) const;

    // Keeps a cut course: cell to cell, replacing what was cut through any of those cells before.
    void follow(const std::vector<std::pair<int32_t, int32_t>> &course);
    void tell(StoryKind kind, double years, const Vec3 *at, std::string title, std::string text);
    // The soil weathered lava has made of a cell: 0 none, 1 as rich as volcanic soil gets.
    double lava_soil(size_t cell) const {
        return lava.empty() ? 0.0 : lava[cell] / 255.0 * (1.0 - fresh[cell] / 255.0);
    }
    bool regional() const { return !influences.empty() || !pale.empty() || !lava.empty(); }
};

namespace craft {
constexpr double kDustFadeYears = 2.0;
constexpr double kFreshFadeYears = 4.0e6;     // basalt weathers to soil
constexpr double kLavaFadeYears = 6.0e7;
constexpr double kEjectaFadeYears = 4.0e7;    // rays fade first
constexpr double kWearYears = 1.0e6;          // the small shapes are worn once in this span
constexpr double kHurriedTickYears = 1.0e3;   // past this, the plates' mountains grow in fewer stages
constexpr double kWearShare = 0.006;          // by this much: half is gone in about 115 million years
constexpr double kInfluenceWm2 = 34.0;        // a full-strength warm or cool influence at its centre
constexpr double kMinInfluenceYears = 1e3, kMaxInfluenceYears = 2e7;
constexpr double kPaleAlbedo = 0.002;         // albedo per unit of Craft::pale
constexpr double kLavaAlbedo = -0.05;         // fresh lava is dark
constexpr double kActiveYears = 2.0e6;        // a volcano nothing feeds goes quiet this long after it is built
}  // namespace craft

// What the influences and the ground's colour do to the climate now.
Climate::Regional regional_climate(const Craft &c, const Climate &climate, double radius_km, double now,
                                   const std::vector<float> &ground_albedo, const std::vector<float> &annual_sun);
// What fresh lava and the player's ground colours add to each climate cell's albedo (empty: nothing).
std::vector<float> ground_albedo(const Craft &c, const Climate &climate);

// Whether the plates feed volcanoes near a place, and how, in words.
std::string volcanic_setting(const TectonicState &plates, const TectonicField &field, double radius_km, const Vec3 &where,
                             bool *fed = nullptr);

// The endowments as edits of the resource editor's kind, on the display cells.
std::vector<ResourceEdit> endowment_edits(const Craft &c, const HexGrid &grid, const std::vector<float> &elevation,
                                          double sea_m, double radius_km, int32_t first_id);

}  // namespace societas

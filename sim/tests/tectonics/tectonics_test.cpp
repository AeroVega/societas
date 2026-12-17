// Restless Ground: the plates as a map (tectonics/tectonics.h), and their
// edits, saves and land work through the simulation.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/sim/hardships.h"
#include "societas/sim/glaciation.h"
#include "societas/tectonics/tectonics.h"

using namespace societas;

TEST_CASE("a glacial shelf joins separate shores only while the sea is lower") {
    const auto grid = HexGrid::get(1);
    std::vector<float> height(grid->cell_count(), -500.0f);
    const int shelf = 0;
    const int a = grid->neighbor(grid->neighbor_begin(shelf));
    const int b = grid->neighbor(grid->neighbor_begin(shelf) + 2);
    height[a] = height[b] = 100.0f;
    height[shelf] = -80.0f;
    auto bridges = glacial_connections(*grid, height, 0.0, 120.0);
    REQUIRE(bridges.size() == 1);
    CHECK(bridges[0].shelf == shelf);
    CHECK(((bridges[0].from == a && bridges[0].to == b) ||
           (bridges[0].from == b && bridges[0].to == a)));
    CHECK(glacial_connections(*grid, height, 0.0, 60.0).empty());
    height[shelf] = 1.0f;
    CHECK(glacial_connections(*grid, height, 0.0, 120.0).empty());
}

namespace {

constexpr int kSpeed1My = 10;  // kSpeeds' 1 million years a second

WorldConfig small_world(uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    return cfg;
}

int plates_used(const TectonicState &s) {
    std::set<int> used(s.plate.begin(), s.plate.end());
    return static_cast<int>(used.size());
}

int count_kind(const TectonicField &f, Boundary b) {
    return static_cast<int>(std::count(f.boundary.begin(), f.boundary.end(), static_cast<uint8_t>(b)));
}

}  // namespace

TEST_CASE("a new world's plates are seeded from its seed, fitted to its land, and derive the same ground twice") {
    Simulation a, b, c;
    std::string error;
    REQUIRE(a.create(small_world(1), error));
    REQUIRE(b.create(small_world(1), error));
    REQUIRE(c.create(small_world(2), error));
    const TectonicState &s = a.tectonics();
    REQUIRE(s.valid());
    CHECK(s == b.tectonics());
    CHECK_FALSE(s == c.tectonics());
    CHECK(s.level == plate_level_for(6));
    // Every plate holds ground; the count suits an Earth-sized world.
    CHECK(plates_used(s) == static_cast<int>(s.plates.size()));
    CHECK(s.plates.size() >= 5);
    CHECK(s.plates.size() <= 16);
    // Both kinds of crust.
    const auto continental = std::count(s.continental.begin(), s.continental.end(), 1);
    CHECK(continental > 0);
    CHECK(continental < static_cast<long>(s.continental.size()));
    // Every plate moves within the speeds the game allows.
    const TectonicField &f = a.tectonic_field();
    REQUIRE(f.ready());
    for (const Plate &p : s.plates) {
        const double mm = length(p.spin) * f.radius_km;  // the fastest point on the plate's equator
        CHECK(mm <= tectonics::kMaxRateMm * 2.5);
    }
    // Plates that move apart and together, volcanoes and faults.
    const int closing = count_kind(f, Boundary::IslandArc) + count_kind(f, Boundary::Margin) +
                        count_kind(f, Boundary::Collision);
    const int opening = count_kind(f, Boundary::Ridge) + count_kind(f, Boundary::Rift);
    MESSAGE(s.plates.size() << " plates; closing cells " << closing << ", opening " << opening << ", transform "
                            << count_kind(f, Boundary::Transform) << "; volcanoes " << f.volcanoes.size()
                            << ", faults " << f.faults.size());
    CHECK(closing > 0);
    CHECK(opening > 0);
    CHECK_FALSE(f.volcanoes.empty());
    CHECK_FALSE(f.faults.empty());
    // Derived again from the same state, the same field.
    const TectonicField again = derive_field(s, f.radius_km, 1);
    CHECK(again.boundary == f.boundary);
    CHECK(again.volcanoes.size() == f.volcanoes.size());
    CHECK(again.faults.size() == f.faults.size());
}

TEST_CASE("the plate edits: push, split, weld and a plume, each refused with a reason when it can't be made") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(1), error));
    const TectonicState base = sim.tectonics();
    const double radius = sim.params().radius_km;
    const Vec3 at = normalize(Vec3{1.0, 0.2, 0.1});
    const Vec3 east = normalize(Vec3{0.9, 0.5, 0.1});
    std::string why;

    // Push: the plate under the pointer turns to move that way at that speed.
    TectonicState pushed = base;
    REQUIRE(push_plate(pushed, at, east, 80.0, radius, why));
    const int p = pushed.plate[HexGrid::get(pushed.level)->cell_at(at)];
    const Vec3 v = plate_velocity(pushed.plates[p], at, radius);
    CHECK(length(v) == doctest::Approx(80.0).epsilon(0.02));
    CHECK(dot(normalize(v), normalize(east - at * dot(east, at))) > 0.99);
    // Too slow or too fast is held to the limits.
    TectonicState fast = base;
    REQUIRE(push_plate(fast, at, east, 1000.0, radius, why));
    CHECK(length(plate_velocity(fast.plates[p], at, radius)) == doctest::Approx(tectonics::kMaxRateMm).epsilon(0.02));
    // A click without a drag is not a push.
    TectonicState still = base;
    CHECK_FALSE(push_plate(still, at, at, 50.0, radius, why));
    CHECK_FALSE(why.empty());
    CHECK(still == base);

    // Split: one more plate, both parts sizeable.
    TectonicState split = base;
    const Vec3 a = sim.grid().center(0);
    const int under = split.plate[HexGrid::get(split.level)->cell_at(at)];
    const Vec3 b = normalize(at + normalize(Vec3{0.0, 0.0, 1.0}) * 0.25);
    (void)a;
    why.clear();
    const bool did_split = split_plate(split, normalize(at - Vec3{0.0, 0.0, 0.25}), b, radius, why);
    INFO("split refused: " << why);
    REQUIRE(did_split);
    CHECK(split.plates.size() == base.plates.size() + 1);
    CHECK(plates_used(split) == static_cast<int>(split.plates.size()));
    CHECK(std::count(split.plate.begin(), split.plate.end(), static_cast<uint8_t>(under)) > 0);
    // A drag too short to cut along is refused.
    TectonicState tiny = base;
    CHECK_FALSE(split_plate(tiny, at, normalize(at + Vec3{0.0, 0.0, 1e-4}), radius, why));
    CHECK(tiny == base);

    // Weld: one plate fewer; the ids stay dense.
    TectonicState welded = base;
    REQUIRE(weld_plates(welded, at, why));
    CHECK(welded.plates.size() == base.plates.size() - 1);
    CHECK(plates_used(welded) == static_cast<int>(welded.plates.size()));
    // Down to the least the crust holds, and no further.
    TectonicState few = base;
    while (few.plates.size() > static_cast<size_t>(tectonics::kMinPlates)) REQUIRE(weld_plates(few, at, why));
    CHECK_FALSE(weld_plates(few, at, why));
    CHECK_FALSE(why.empty());

    // A plume: added, then taken away by a second click; at most six.
    TectonicState plume = base;
    REQUIRE(toggle_hotspot(plume, at, radius, why));
    CHECK(plume.hotspots.size() == base.hotspots.size() + 1);
    REQUIRE(toggle_hotspot(plume, at, radius, why));
    CHECK(plume.hotspots.size() == base.hotspots.size());
    TectonicState many = base;
    many.hotspots.clear();
    for (int i = 0; i < tectonics::kMaxHotspots; ++i) {
        const double lon = i * 1.0;
        REQUIRE(toggle_hotspot(many, normalize(Vec3{std::cos(lon), std::sin(lon), 0.1}), radius, why));
    }
    CHECK_FALSE(toggle_hotspot(many, normalize(Vec3{0.0, 0.0, 1.0}), radius, why));
    CHECK_FALSE(why.empty());
    const TectonicField with_plume = derive_field(plume.hotspots.empty() ? many : plume, radius, 1);
    CHECK(std::any_of(with_plume.volcanoes.begin(), with_plume.volcanoes.end(),
                      [](const Volcano &v) { return v.kind == VolcanoKind::Hotspot; }));
}

TEST_CASE("a sliding step in a continental seam does not punch holes through nearby uplift") {
    const auto g = HexGrid::get(6);
    TectonicState s;
    s.level = 6;
    s.plates.resize(2);
    s.continental.assign(g->cell_count(), 1);
    const Vec3 normal = normalize(Vec3{0.1, 1.0, 0.37});
    for (int i = 0; i < g->cell_count(); ++i) s.plate.push_back(dot(g->center(i), normal) > 0.0);
    const Vec3 mid = normalize(cross(normal, Vec3{0, 0, 1}));
    s.plates[0].spin = spin_toward(mid, mid + normal, 50, 6371);
    s.plates[1].spin = s.plates[0].spin * -1.0;
    const auto f = derive_field(s, 6371, 1);
    int checked = 0, gaps = 0;
    for (int i = 0; i < g->cell_count(); ++i) {
        if (f.boundary[i] != static_cast<uint8_t>(Boundary::Collision)) continue;
        for (int e = g->neighbor_begin(i); e < g->neighbor_end(i); ++e) {
            const int j = g->neighbor(e);
            if (s.plate[i] != s.plate[j]) continue;
            for (int k = g->neighbor_begin(j); k < g->neighbor_end(j); ++k) {
                const int c = g->neighbor(k);
                if (s.plate[i] != s.plate[c]) continue;
                ++checked;
                if (f.up_w[c] <= 0.0f) ++gaps;
            }
        }
    }
    CHECK(checked > 0);
    CHECK(gaps == 0);
}

TEST_CASE("a drawn range is one undoable split and two pushes with the same hazards and hardships") {
    Simulation stamp, manual;
    std::string error;
    REQUIRE(stamp.create(small_world(), error));
    REQUIRE(manual.create(small_world(), error));
    const auto before = stamp.tectonics();
    const Vec3 at = normalize(Vec3{1.0, 0.2, 0.1});
    const Vec3 a = normalize(at - Vec3{0.0, 0.0, 0.25});
    const Vec3 b = normalize(at + Vec3{0.0, 0.0, 0.25});
    stamp.apply(Command::plates(PlateEdit::Range, a, a));
    CHECK(stamp.tectonics() == before);
    stamp.apply(Command::plates(PlateEdit::Range, a, b, 60.0));
    REQUIRE(stamp.plate_refusal().empty());
    const auto after = stamp.tectonics();
    REQUIRE(after.plates.size() == before.plates.size() + 1);
    stamp.apply(Command::of(CommandType::Undo));
    CHECK(stamp.tectonics() == before);
    stamp.apply(Command::of(CommandType::Redo));
    CHECK(stamp.tectonics() == after);
    manual.apply(Command::plates(PlateEdit::Split, a, b));
    const auto g = HexGrid::get(before.level);
    const int old = before.plate[g->cell_at(a)], added = static_cast<int>(before.plates.size());
    const Vec3 mid = normalize(a + b), normal = normalize(cross(a, b));
    for (int side : {old, added}) {
        int pick = -1;
        for (int i = 0; i < g->cell_count(); ++i)
            if (manual.tectonics().plate[i] == side && (pick < 0 || dot(mid, g->center(i)) > dot(mid, g->center(pick))))
                pick = i;
        REQUIRE(pick >= 0);
        const Vec3 here = g->center(pick);
        manual.apply(Command::plates(PlateEdit::Push, here, here + normal * (side == old ? 1.0 : -1.0), 60.0));
    }
    const auto &f = stamp.tectonic_field(), &other = manual.tectonic_field();
    CHECK(f.boundary == other.boundary);
    CHECK(f.up_h == other.up_h);
    CHECK(f.volcanic == other.volcanic);
    REQUIRE(f.volcanoes.size() == other.volcanoes.size());
    for (size_t i = 0; i < f.volcanoes.size(); ++i) CHECK(f.volcanoes[i].cell == other.volcanoes[i].cell);
    int closing = 0;
    for (int i = 0; i < g->cell_count(); ++i)
        if (after.plate[i] == added && f.across[i] == old && f.closing_mm[i] > 0) ++closing;
    CHECK(closing > 0);
    const auto left = survey_hardships(stamp), right = survey_hardships(manual);
    for (int i = 0; i < kHardshipCount; ++i)
        CHECK(left->stage.readings[i].score == right->stage.readings[i].score);
    const auto bytes = stamp.save();
    Simulation loaded;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    CHECK(loaded.tectonics() == after);
}

TEST_CASE("plate edits go through the command log: undone, redone, saved, replayed, and refused once locked") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(1), error));
    sim.apply(Command::set_paused(true));
    const TectonicState before = sim.tectonics();
    const uint64_t serial = sim.tectonic_serial();
    const Vec3 at = normalize(Vec3{1.0, 0.2, 0.1});
    sim.apply(Command::plates(PlateEdit::Hotspot, at, at));
    CHECK(sim.plate_refusal().empty());
    CHECK(sim.tectonics().hotspots.size() == before.hotspots.size() + 1);
    CHECK(sim.tectonic_serial() != serial);
    sim.apply(Command::plates(PlateEdit::Push, at, normalize(Vec3{0.9, 0.5, 0.1}), 70.0));
    const TectonicState after = sim.tectonics();
    sim.apply(Command::of(CommandType::Undo));
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.tectonics() == before);
    sim.apply(Command::of(CommandType::Redo));
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.tectonics() == after);
    // A refused edit says why and changes nothing.
    sim.apply(Command::plates(PlateEdit::Push, at, at, 50.0));
    CHECK_FALSE(sim.plate_refusal().empty());
    CHECK(sim.tectonics() == after);

    // Saved and reopened: the same plates and the same ground.
    const std::vector<uint8_t> bytes = sim.save();
    Simulation loaded;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    CHECK(loaded.tectonics() == sim.tectonics());
    CHECK(loaded.state_hash() == sim.state_hash());
    CHECK(loaded.tectonic_field().boundary == sim.tectonic_field().boundary);

    // A corrupt plate is refused.
    TectonicState bad = sim.tectonics();
    bad.plate[0] = static_cast<uint8_t>(bad.plates.size() + 3);
    CHECK_FALSE(bad.valid());
    ByteWriter w;
    bad.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    TectonicState read;
    CHECK_FALSE(read.load(r));

    // Locked: Part 1's edits no longer reach the plates.
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const TectonicState frozen = sim.tectonics();
    sim.apply(Command::plates(PlateEdit::Hotspot, normalize(Vec3{0.0, 1.0, 0.0}), normalize(Vec3{0.0, 1.0, 0.0})));
    CHECK(sim.tectonics() == frozen);
}

TEST_CASE("while time runs the boundaries rework the land toward their shapes, within gravity's limits") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(1), error));
    sim.apply(Command::set_paused(true));
    const TectonicField &f = sim.tectonic_field();
    const UpliftMap u = build_uplift(f, sim.grid(), 1);
    REQUIRE(u.ready());
    // A flat world at sea level moves toward the targets and never past them.
    const int n = sim.grid().cell_count();
    std::vector<float> flat(n, 0.0f);
    const int changed = apply_uplift(u, flat, 0.0, 2e6, -8000.0, 8000.0);
    CHECK(changed > 0);
    int rose = 0, sank = 0;
    for (int c = 0; c < n; ++c) {
        CHECK(flat[c] >= -8000.0f);
        CHECK(flat[c] <= 8000.0f);
        if (flat[c] > 1.0f) {
            ++rose;
            CHECK(flat[c] <= u.up_h[c] + 1.0f);
        } else if (flat[c] < -1.0f) {
            ++sank;
            CHECK(flat[c] >= u.down_h[c] - 1.0f);
        }
    }
    CHECK(rose > 0);
    CHECK(sank > 0);
    // The same years in one step or in many give nearly the same land.
    std::vector<float> one(n, 0.0f), many(n, 0.0f);
    apply_uplift(u, one, 0.0, 1e6, -8000.0, 8000.0);
    for (int i = 0; i < 10; ++i) apply_uplift(u, many, 0.0, 1e5, -8000.0, 8000.0);
    double worst = 0.0;
    for (int c = 0; c < n; ++c) worst = std::max(worst, static_cast<double>(std::fabs(one[c] - many[c])));
    CHECK(worst < 150.0);

    // Through the simulation: ten million years change the land near the edges.
    const std::vector<float> start = sim.elevation();
    sim.apply(Command::set_speed(kSpeed1My));
    sim.apply(Command::set_paused(false));
    for (int i = 0; i < 300; ++i) sim.step();
    int moved = 0;
    for (int c = 0; c < n; ++c) moved += std::fabs(sim.elevation()[c] - start[c]) > 50.0f;
    MESSAGE(moved << " of " << n << " cells moved more than 50 m in 10 million years");
    CHECK(moved > 0);
    CHECK(moved < n / 2);
}


TEST_CASE("erosion and drift change relief deterministically and undo together with plate ownership") {
    Simulation a, b;
    std::string error;
    REQUIRE(a.create(small_world(), error));
    REQUIRE(b.create(small_world(), error));
    for (ActKind kind : {ActKind::Erode, ActKind::Drift}) {
        const auto before = a.elevation();
        const auto plates = a.tectonics();
        const Command cmd = Command::make_act(static_cast<int>(kind), Vec3{1, 0, 0});
        for (Simulation *s : {&a, &b}) {
            s->apply(cmd);
            s->settle();
        }
        CHECK(a.state_hash() == b.state_hash());
        CHECK(a.elevation() != before);
        if (kind == ActKind::Drift) CHECK(a.tectonics().plate != plates.plate);
        else {
            int cut = 0, fill = 0;
            for (int i = 0; i < a.grid().cell_count(); ++i) {
                if (a.elevation()[i] < before[i]) ++cut;
                if (a.elevation()[i] > before[i]) ++fill;
            }
            CHECK(cut > 0);
            CHECK(fill > 0);
        }
        a.apply(Command::of(CommandType::Undo));
        a.settle();
        CHECK(a.elevation() == before);
        CHECK(a.tectonics() == plates);
        a.apply(Command::of(CommandType::Redo));
        a.settle();
        CHECK(a.elevation() == b.elevation());
        CHECK(a.tectonics() == b.tectonics());
        const auto bytes = a.save();
        Simulation loaded;
        REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
        CHECK(a.state_hash() == loaded.state_hash());
    }
}

TEST_CASE("a rift opens its new seam and carbon pulses respect the commit") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    Vec3 at = normalize(Vec3{1.0, 0.2, 0.1});
    const Vec3 a = normalize(at - Vec3{0, 0, 0.25}), b = normalize(at + Vec3{0, 0, 0.25});
    const int plate = sim.tectonics().plate[sim.tectonic_field().cell_at(a)];
    const int added = static_cast<int>(sim.tectonics().plates.size());
    sim.apply(Command::plates(PlateEdit::Rift, a, b, 60));
    REQUIRE(sim.plate_refusal().empty());
    const auto &field = sim.tectonic_field();
    int opening = 0;
    for (int i = 0; i < field.grid->cell_count(); ++i)
        if (sim.tectonics().plate[i] == added && field.across[i] == plate && field.closing_mm[i] < 0) ++opening;
    CHECK(opening > 0);
    auto pulse = [&](ActKind k) { sim.apply(Command::make_act(static_cast<int>(k), at)); };
    auto carbon = [&]() { return sim.atmosphere().partial_bar[gas_index("carbon_dioxide")]; };
    const double air = carbon();
    pulse(ActKind::Outgas);
    CHECK(carbon() == 2 * air);
    pulse(ActKind::Weathering);
    CHECK(carbon() == air);
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const auto hash = sim.state_hash();
    for (ActKind k : {ActKind::Outgas, ActKind::Weathering, ActKind::Drift, ActKind::Erode}) pulse(k);
    CHECK(sim.state_hash() == hash);
}

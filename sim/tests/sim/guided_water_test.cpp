// A river cut by the player, and the preview of what a change would do to the water (sim/process_preview.h).
#include <algorithm>
#include <cmath>

#include "doctest/doctest.h"
#include "societas/sim/process_preview.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void make(Simulation &sim, uint64_t seed = 3) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
}

// The world as the preview reads it, with a mild wet climate everywhere so only the land decides.
ProcessWorld world_of(const Simulation &sim) {
    ProcessWorld w;
    w.grid = std::make_shared<HexGrid>(sim.grid().level());
    w.elevation = sim.elevation();
    w.temp_c.assign(w.elevation.size(), 12.0f);
    w.rain_mm.assign(w.elevation.size(), 1200.0f);
    w.fine = sim.craft().fine;
    w.guides = sim.craft().guides;
    w.radius_km = sim.params().radius_km;
    w.sea_m = sim.params().ocean_level_m;
    w.seed = sim.config().seed;
    w.next_id = static_cast<uint64_t>(sim.craft().next_id);
    return w;
}

Drainage drain(const ProcessWorld &w) {
    return build_drainage(*w.grid, w.elevation, w.sea_m, w.temp_c, w.rain_mm, w.radius_km, with_guides(w.guides, w.elevation));
}

// A line from high ground to the nearest sea, bent aside on the way, as a player might draw one.
std::vector<Vec3> line_to_the_sea(const Simulation &sim) {
    const HexGrid &g = sim.grid();
    const double sea = sim.params().ocean_level_m, radius = sim.params().radius_km;
    for (int c = 0; c < g.cell_count(); c += 7) {
        if (sim.elevation()[c] < sea + 900.0) continue;
        int best = -1;
        double nearest = 1e9;
        for (int k = 0; k < g.cell_count(); ++k) {
            if (sim.elevation()[k] > sea - 100.0) continue;
            const double km = angle_between(g.center(c), g.center(k)) * radius;
            if (km < nearest) nearest = km, best = k;
        }
        if (best < 0 || nearest < 700.0 || nearest > 2500.0) continue;
        const Vec3 a = g.center(c), b = g.center(best);
        const Vec3 aside = normalize(cross(a, b)) * (150.0 / radius);
        return {a, normalize(a * 0.5 + b * 0.5 + aside), b};
    }
    return {};
}

Command river(const std::vector<Vec3> &line) {
    return Command::shape_path(static_cast<int32_t>(PathTool::River), line, 8.0, 250.0);
}

// Every land cell's water ends somewhere: the order lists each once, downstream first from the back.
void check_connected(const Drainage &d) {
    std::vector<uint8_t> seen(static_cast<size_t>(d.cells), 0);
    size_t land = 0;
    for (auto it = d.order.rbegin(); it != d.order.rend(); ++it) {
        const int r = d.receiver[*it];
        if (r >= 0 && d.land[r]) REQUIRE(seen[r]);  // no cycle: what it drains to came first
        seen[*it] = 1;
    }
    for (uint8_t l : d.land) land += l;
    CHECK(d.order.size() == land);
}

}  // namespace

TEST_CASE("a cut river keeps its course, and the preview is what the order does") {
    Simulation sim;
    make(sim);
    const std::vector<Vec3> line = line_to_the_sea(sim);
    REQUIRE(line.size() == 3);

    const ProcessWorld before = world_of(sim);
    PathOrder order;
    order.tool = PathTool::River;
    order.points = line;
    order.half_km = 8.0;
    order.amount_m = 250.0;
    ProcessWorld forecast;
    std::vector<std::pair<int32_t, int32_t>> course;
    REQUIRE(propose(before, &order, nullptr, forecast, &course));
    REQUIRE(course.size() > 5);
    CHECK(before.elevation == sim.elevation());  // a preview touches nothing
    CHECK(sim.craft().guides.empty());

    sim.apply(river(line));
    const ProcessWorld after = world_of(sim);
    CHECK(after.elevation == forecast.elevation);
    CHECK(after.guides == forecast.guides);
    CHECK(!after.guides.empty());

    // The water runs down the line that was drawn.
    const Drainage d = drain(after);
    size_t followed = 0;
    for (const auto &[from, to] : course) followed += d.receiver[from] == to;
    CHECK(followed >= course.size() * 9 / 10);
    check_connected(d);

    // The layer says so, and marks the change as one not yet made only when it is.
    const DrainageProcess drainage;
    const Vec3 centre = line[1];
    const ProcessLayer now = drainage.show(before, nullptr, {}, centre, 1500.0);
    const ProcessLayer then = drainage.show(before, &forecast, course, centre, 1500.0);
    CHECK(!now.forecast);
    CHECK(then.forecast);
    auto count = [](const ProcessLayer &l, PreviewLineKind kind) {
        return std::count_if(l.lines.begin(), l.lines.end(), [&](const PreviewLine &x) { return x.kind == kind; });
    };
    CHECK(count(now, PreviewLineKind::River) > 0);
    CHECK(count(now, PreviewLineKind::Divide) > 0);
    CHECK(count(now, PreviewLineKind::Gained) == 0);
    CHECK(count(then, PreviewLineKind::Gained) > 0);
    CHECK(!now.notes.empty());
    CHECK(!then.notes.empty());

    // Saved and reopened, the course holds.
    const std::vector<uint8_t> bytes = sim.save();
    Simulation again;
    std::string error;
    REQUIRE(again.load(bytes.data(), bytes.size(), error));
    CHECK(again.craft().guides == sim.craft().guides);
    CHECK(drain(world_of(again)).receiver == d.receiver);

    // Undone, the land and its water are as they were; redone, the course is back.
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.craft().guides.empty());
    CHECK(sim.elevation() == before.elevation);
    CHECK(drain(world_of(sim)).receiver == drain(before).receiver);
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.craft().guides == after.guides);
    CHECK(sim.elevation() == after.elevation);

    // The people live on the same river: what feeds, waters and carries them follows the cut course too.
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const Drainage &lived = sim.society_world().drainage();
    size_t kept = 0;
    for (const auto &[from, to] : course) kept += lived.receiver[from] == to;
    CHECK(kept >= course.size() * 9 / 10);
}

TEST_CASE("ground raised across a cut river turns the water, and no water is lost or runs in a circle") {
    Simulation sim;
    make(sim, 7);
    const std::vector<Vec3> line = line_to_the_sea(sim);
    REQUIRE(line.size() == 3);
    sim.apply(river(line));
    const std::vector<Diversion> cut = sim.craft().guides;
    const size_t followed = with_guides(cut, sim.elevation()).size();

    // A ridge across the middle of the line.
    const Vec3 mid = line[1], along = normalize(cross(cross(line[0], line[2]), mid));
    const double half = 150.0 / sim.params().radius_km;
    sim.apply(Command::shape_path(static_cast<int32_t>(PathTool::Ridge),
                                  {normalize(mid - along * half), mid, normalize(mid + along * half)}, 30.0, 2000.0));
    CHECK(with_guides(sim.craft().guides, sim.elevation()).size() < followed);
    check_connected(drain(world_of(sim)));

    // A basin sunk on the line gathers water instead, and can be undone.
    AreaOrder order;
    order.tool = AreaTool::Basin;
    order.center = line[1];
    order.radius_km = 250.0;
    order.amount_m = 1500.0;
    ProcessWorld forecast;
    REQUIRE(propose(world_of(sim), nullptr, &order, forecast));
    const std::vector<float> ridged = sim.elevation();
    sim.apply(Command::shaping(CommandType::ShapeArea, static_cast<int32_t>(AreaTool::Basin), line[1], 250.0, 1500.0, 0.0, order.hardness));
    CHECK(sim.elevation() == forecast.elevation);
    check_connected(drain(world_of(sim)));
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.elevation() == ridged);
}

TEST_CASE("the same orders on the same planet cut the same courses") {
    Simulation a, b;
    make(a, 11);
    make(b, 11);
    const std::vector<Vec3> line = line_to_the_sea(a);
    REQUIRE(line.size() == 3);
    a.apply(river(line));
    b.apply(river(line));
    CHECK(a.elevation() == b.elevation());
    CHECK(a.craft().guides == b.craft().guides);
}

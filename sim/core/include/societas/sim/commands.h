#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/planet/planet.h"
#include "societas/terrain/brush.h"

namespace societas {

// Player actions travel to the sim as commands (technical design 4.2). They
// are applied at a tick boundary and recorded with that tick, so a planet can
// be replayed exactly from its seed and its command log (3.3).
enum class CommandType : int32_t {
    SetParams = 0,  // replace the planet parameters
    Brush = 1,      // one brush stroke
    SetSpeed = 2,   // time speed index into Simulation::kSpeeds
    SetPaused = 3,
    SetDeveloperMode = 4,  // open (or close) the engine's full parameter ranges
    BeginStroke = 5,       // brush strokes until EndStroke form one undo step
    EndStroke = 6,
    Undo = 7,
    Redo = 8,
    Act = 9,  // an act at planetary scale (sim/fate.h): `act` at `brush.center`
    // Part 2 (sim/eon.h, sim/society.h).
    Commit = 10,       // begin the age of life: lock the planet and run the eons
    NameSpecies = 11,  // the first tool users' name, in `text`
    Rain = 12,         // paid rain centred on `brush.center`
    // Sprint 6.
    ClearSkies = 13,   // paid clear skies (the rain held back) centred on `brush.center`
    SetAttention = 14, // how often time stops for events: `act` is an Attention
    RunToEvent = 15,   // top speed until an event eligible to pause
    // Sprint 7.
    MoveRiver = 16,    // move the river nearest `brush.center` through it (sim/river_tool.h)
    RenamePeople = 17, // the people `speed_index` is now called `text`
    // Sprint 10 (sim/land_tools.h).
    ShapeLand = 18,    // raise (brush.kind Raise) or lower (Lower) the ground at `brush.center` by `brush.strength` m
    RevealSalt = 19,   // lay bare the salt of the dry hollow at `brush.center`
    // Dec 7, 2026 (owner decision).
    SetEarthUnits = 20,  // `flag`: Part 2's slow speeds count Earth's seconds to weeks, not the planet's own
    // Where the story begins: the first peoples' place, chosen before the commit (sim/start.h).
    ChooseStart = 21,    // the start's direction in `brush.center`
    // Restless Ground (tectonics/tectonics.h): a plate edit before the commit, `act` a PlateEdit,
    // from `brush.from` to `brush.center` (a push's speed in `brush.strength`, mm a year).
    Plates = 22,
    // Part 2: ease the restless ground (a volcano or a fault) nearest `brush.center` (sim/upheaval.h).
    EaseGround = 23,
    Promise = 24,  // act selects a five-year promise
    NextSeason = 25,  // at once to the season's end, and pause: past any speed cap, so refused where there is one (RunUntil::Season)
    LightFlame = 26,  // act: the founding group
    PassFlame = 27,   // act: a living branch of the current line
    FlameYear = 28,   // the same for up to four seasons, stopping for a decision
    ThirdPath = 29,   // act: best forecast; text and center: a possible camp
    Inspire = 30,     // act: group, speed_index: calling, rite or envoy mission
    Climate = 31,     // speed_index: WeatherTool, act: wind turn
    Rename = 32,      // Towns and Cities: the NameKind `act`, `speed_index` (or the region at `brush.center`), is now called `text`
    // Powers That Grow (sim/powers.h): the power `act` (a dock index: a spring, a pass, plague or blight)
    // at `brush.center`; a pass opens with `flag` and closes without.
    Power = 33,
    Follow = 34,      // A Ledger for a Growing World: follow (`flag`) or stop following the ledger::FollowKind `act`, id `speed_index`
    NewsOverride = 35, // News That Scales: override InterruptKind `act` (-1 resets all) to news::Override `speed_index`
    Refuge = 36,  // Life ashore: shelter a wild kind (act), or leave the land alone (-1)
    HerdPassage = 37,  // late eons: shorten (-1), keep (0) or extend (1) a migration
    Glaciation = 38,  // cross the exposed shelf (1), or leave it alone (0)
    PeaceCouncil = 39,  // act: the Record entry of the specific war
    AcceptChallenge = 40,  // act: unique offer id
    ObserveChallenge = 41, // act: watched cell, or -1 when the player looks away
    // Sandbox and Chronicles (sim/modes.h).
    ChooseMode = 42,     // act: the PlayMode chosen when societies emerge (or on an older save)
    // The resource editor (sim/play.h): add (`flag`) or remove the ResourceKind `act` at `brush.center`;
    // `speed_index` the good (a mineral, a wild kind or a stock), `brush.strength` an amount (stocks),
    // `brush.radius_km` the rings around the place (Sandbox), `text` the group id of a stock edit.
    EditResource = 43,
    GenerationJump = 44,  // act 1: take the earned jump (a generation, run by the real simulation); 0: stop it early
    // Reimagine Part One (sim/landforms.h, sim/craft.h): the worldbuilder's hand, before the commit.
    Sculpt = 45,        // `act` a SculptMode at `brush.center`: `brush.radius_km`, `brush.strength`, `hardness`, `level`
    ShapePath = 46,     // `act` a PathTool along `path`: half its width in `brush.radius_km`, metres in `brush.strength`
    ShapeArea = 47,     // `act` an AreaTool at `brush.center`: `brush.radius_km`, `brush.strength` m, `hardness`
    Impact = 48,        // `act` an ImpactorKind: km across in `brush.radius_km`, km/s in `brush.strength`, degrees in `level`, `heading`
    RaiseVolcano = 49,  // `act` a VolcanoForm: `brush.radius_km`, `brush.strength` m, years to build in `level`
    Endow = 50,         // `act` a ResourceKind, `speed_index` the good (-2: clear the edits here), `flag` adds: `brush.radius_km`, amount in `brush.strength`
    Influence = 51,     // `act` an InfluenceKind (-1: lift those here): `brush.radius_km`, `brush.strength` 0 to 1, years to fade in `level`
    PlanetWater = 52,   // water added to (or, below 0, taken from) the planet, as metres of its sea level in `brush.strength`
    Air = 53,           // the gas `act` now stands at `brush.strength` bar
    GroundColour = 54,  // `act` 0 paler, 1 darker, 2 as it was: `brush.radius_km`, `brush.strength` 0 to 1
    RenewNature = 55,   // an older world takes up the newest winds, seas and geology
    // The age of life, a chapter at a time (sim/ages.h). Commit passes straight through it.
    BeginAges = 56,     // the planet's settings lock, and its history from here is planned
    AdvanceAge = 57,    // from the chapter `act` (the one now standing) to the next; `flag`: on to the first tool users
    RestoreAge = 58,    // this chapter's land as it was before the player changed it
    // Clear Instruments: a playtester's hold on Part 2's clock (Simulation::Playtest); never a player's, but for Observe.
    Playtest = 59,      // the PlaytestAid `act`, on or off by `flag` (RunToYear: the era year in `brush.strength`)
    // Let Time Run (society.h, RunUntil).
    RunUntil = 60,      // `act` a RunUntil: time runs until a result, a decision or the season's end, or (0) under ordinary rules again
};
constexpr int32_t kLastCommandType = 60;
constexpr int32_t kFirstShapingCommand = 45;
constexpr int32_t kLastShapingCommand = 55;

enum class PlaytestAid : int32_t {
    Uncapped = 0,   // every speed is open, whatever the mode allows
    NoStops = 1,    // news is still told, but never stops or slows time
    RunToYear = 2,  // run at the fastest speed allowed, and stop on this year exactly
    Beast = 3,      // a legendary beast of kind `speed_index` lives near `brush.center`, whatever the odds (sim/legends.h)
    Observe = 4,    // the world is watched, not managed (Society::observing): the game sends it from a setting
    Experiment = 5,  // a watched world's environmental tools are open and free (Society::experimenting)
};
constexpr int32_t kLastPlaytestAid = 5;

enum class PlateEdit : int32_t { Push = 0, Split = 1, Weld = 2, Hotspot = 3, Range = 4, Rift = 5 };
constexpr int32_t kLastPlateEdit = 5;

// Towns and Cities: what the player can rename besides a people (RenamePeople) and the species.
enum class NameKind : int32_t {
    Place = 0,    // a settlement (a group id)
    Region = 1,   // the region at a direction (its world-named land: "the open land of Kikeikai")
    Volcano = 2,  // a volcano (its feature index)
    Fault = 3,    // a fault (its feature index)
    Person = 4,   // a Great Person (their place in Society::lives)
};
constexpr int32_t kLastNameKind = 4;

struct Command {
    CommandType type = CommandType::SetParams;
    PlanetParams params;
    uint32_t param_mask = kParamAll;
    BrushStroke brush;
    int32_t speed_index = 0;
    bool paused = false;
    bool flag = false;  // SetDeveloperMode: on or off
    int32_t act = 0;    // Act: an ActKind
    std::string text;   // NameSpecies: the name
    // The shaping commands' own (written only for them).
    double level = 0.0, hardness = 0.0, heading = 0.0;
    std::vector<Vec3> path;

    static Command shaping(CommandType type, int32_t act, const Vec3 &where, double radius_km, double strength,
                           double level = 0.0, double hardness = 0.0, double heading = 0.0) {
        Command c;
        c.type = type;
        c.act = act;
        c.brush.center = where;
        c.brush.radius_km = radius_km;
        c.brush.strength = strength;
        c.level = level;
        c.hardness = hardness;
        c.heading = heading;
        return c;
    }
    static Command shape_path(int32_t tool, std::vector<Vec3> points, double half_km, double amount_m) {
        Command c = shaping(CommandType::ShapePath, tool, points.empty() ? Vec3{0.0, 0.0, 1.0} : points.front(), half_km, amount_m);
        c.path = std::move(points);
        return c;
    }

    static Command set_params(const PlanetParams &p, uint32_t mask = kParamAll) {
        Command c;
        c.type = CommandType::SetParams;
        c.params = p;
        c.param_mask = mask;
        return c;
    }
    static Command stroke(const BrushStroke &b) {
        Command c;
        c.type = CommandType::Brush;
        c.brush = b;
        return c;
    }
    static Command choose_mode(int32_t mode) {
        Command c;
        c.type = CommandType::ChooseMode;
        c.act = mode;
        return c;
    }
    static Command edit_resource(int32_t kind, int32_t good, bool add, const Vec3 &where, int32_t rings = 0,
                                 double amount = 0.0, int32_t group = -1, double quoted_cost = -1.0,
                                 int32_t quoted_edits = -1) {
        Command c;
        c.type = CommandType::EditResource;
        c.act = kind;
        c.speed_index = good;
        c.flag = add;
        c.brush.center = where;
        c.brush.radius_km = rings;
        c.brush.strength = amount;
        c.text = group >= 0 ? std::to_string(group) : std::string();
        // What the player was shown (ResourceQuote in sim/play.h): "group;price;edits made".
        if (quoted_cost >= 0.0)
            c.text = std::to_string(group) + ";" + std::to_string(quoted_cost) + ";" + std::to_string(quoted_edits);
        return c;
    }
    static Command inspire(int32_t group, int32_t choice) {
        Command c;
        c.type = CommandType::Inspire;
        c.act = group;
        c.speed_index = choice;
        return c;
    }
    static Command peace_council(int32_t war_record) {
        Command c;
        c.type = CommandType::PeaceCouncil;
        c.act = war_record;
        return c;
    }
    static Command generation_jump(bool start, double years = 0.0) {
        Command c;
        c.type = CommandType::GenerationJump;
        c.act = start ? 1 : 0;
        c.brush.strength = years;
        return c;
    }
    static Command run_until(int32_t goal) {
        Command c;
        c.type = CommandType::RunUntil;
        c.act = goal;
        return c;
    }
    static Command set_speed(int index) {
        Command c;
        c.type = CommandType::SetSpeed;
        c.speed_index = index;
        return c;
    }
    static Command set_earth_units(bool earth) {
        Command c;
        c.type = CommandType::SetEarthUnits;
        c.flag = earth;
        return c;
    }
    static Command playtest(PlaytestAid aid, bool on, double era_years = 0.0) {
        Command c;
        c.type = CommandType::Playtest;
        c.act = static_cast<int32_t>(aid);
        c.flag = on;
        c.brush.strength = era_years;
        return c;
    }
    static Command place_beast(int kind, const Vec3 &where) {
        Command c = playtest(PlaytestAid::Beast, true);
        c.speed_index = kind;
        c.brush.center = where;
        return c;
    }
    static Command choose_start(const Vec3 &where) {
        Command c;
        c.type = CommandType::ChooseStart;
        c.brush.center = where;
        return c;
    }
    static Command plates(PlateEdit edit, const Vec3 &from, const Vec3 &to, double rate_mm = 50.0) {
        Command c;
        c.type = CommandType::Plates;
        c.act = static_cast<int32_t>(edit);
        c.brush.from = from;
        c.brush.center = to;
        c.brush.strength = rate_mm;
        return c;
    }
    static Command ease_ground(const Vec3 &where) {
        Command c;
        c.type = CommandType::EaseGround;
        c.brush.center = where;
        return c;
    }
    static Command set_paused(bool p) {
        Command c;
        c.type = CommandType::SetPaused;
        c.paused = p;
        return c;
    }
    static Command set_developer_mode(bool on) {
        Command c;
        c.type = CommandType::SetDeveloperMode;
        c.flag = on;
        return c;
    }
    static Command make_act(int32_t kind, const Vec3 &where) {
        Command c;
        c.type = CommandType::Act;
        c.act = kind;
        c.brush.center = where;
        return c;
    }
    // The moon-forming impact (ActKind 3): the moon's mass (planet masses)
    // and distance (planet radii) travel in the brush fields.
    static Command moon_impact(const Vec3 &where, double mass, double distance) {
        Command c = make_act(3, where);
        c.brush.strength = mass;
        c.brush.radius_km = distance;
        return c;
    }
    static Command of(CommandType type) {
        Command c;
        c.type = type;
        return c;
    }
    static Command name_species(const std::string &name) {
        Command c = of(CommandType::NameSpecies);
        c.text = name;
        return c;
    }
    static Command rain(const Vec3 &where, int turn = 0) {
        Command c = of(CommandType::Rain);
        c.act = turn;
        c.brush.center = where;
        return c;
    }
    static Command clear_skies(const Vec3 &where, int turn = 0) {
        Command c = of(CommandType::ClearSkies);
        c.act = turn;
        c.brush.center = where;
        return c;
    }
    static Command move_river(const Vec3 &where) {
        Command c = of(CommandType::MoveRiver);
        c.brush.center = where;
        return c;
    }
    // `rings`: Sandbox's broad brush (land_tools.h); the other modes ignore it.
    static Command shape_land(const Vec3 &where, bool raise, double step_m, int rings = 0) {
        Command c = of(CommandType::ShapeLand);
        c.brush.center = where;
        c.brush.kind = raise ? BrushKind::Raise : BrushKind::Lower;
        c.brush.strength = step_m;
        c.brush.radius_km = rings;
        return c;
    }
    static Command reveal_salt(const Vec3 &where) {
        Command c = of(CommandType::RevealSalt);
        c.brush.center = where;
        return c;
    }
    static Command rename_people(int32_t people, const std::string &name) {
        Command c = of(CommandType::RenamePeople);
        c.speed_index = people;
        c.text = name;
        return c;
    }
    static Command rename(NameKind kind, int32_t id, const std::string &name, const Vec3 &where = Vec3{0.0, 0.0, 1.0}) {
        Command c = of(CommandType::Rename);
        c.act = static_cast<int32_t>(kind);
        c.speed_index = id;
        c.brush.center = where;
        c.text = name;
        return c;
    }
    static Command power(int32_t tool, const Vec3 &where, bool open = true) {
        Command c = of(CommandType::Power);
        c.act = tool;
        c.flag = open;
        c.brush.center = where;
        return c;
    }
    static Command climate(int32_t weather_tool, const Vec3 &where, int turn = 0) {
        Command c = of(CommandType::Climate);
        c.speed_index = weather_tool;
        c.act = turn;
        c.brush.center = where;
        return c;
    }
    static Command follow(int32_t kind, int32_t id, bool on) {
        Command c = of(CommandType::Follow);
        c.act = kind;
        c.speed_index = id;
        c.flag = on;
        return c;
    }
    static Command set_attention(int32_t level) {
        Command c = of(CommandType::SetAttention);
        c.act = level;
        return c;
    }
    static Command news_override(int32_t kind, int32_t mode) {
        Command c = of(CommandType::NewsOverride);
        c.act = kind;
        c.speed_index = mode;
        return c;
    }
};

struct RecordedCommand {
    uint64_t tick = 0;
    Command command;
};

}  // namespace societas

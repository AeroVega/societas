#pragma once
#include <cstdint>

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
};
constexpr int32_t kLastCommandTypeV1 = 3;
constexpr int32_t kLastCommandType = 8;

struct Command {
    CommandType type = CommandType::SetParams;
    PlanetParams params;
    uint32_t param_mask = kParamAll;
    BrushStroke brush;
    int32_t speed_index = 0;
    bool paused = false;
    bool flag = false;  // SetDeveloperMode: on or off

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
    static Command set_speed(int index) {
        Command c;
        c.type = CommandType::SetSpeed;
        c.speed_index = index;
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
    static Command of(CommandType type) {
        Command c;
        c.type = type;
        return c;
    }
};

struct RecordedCommand {
    uint64_t tick = 0;
    Command command;
};

}  // namespace societas

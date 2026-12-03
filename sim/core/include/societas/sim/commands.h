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
};

// Which PlanetParams fields a SetParams command changes. Merging happens when
// the command is applied, so two quick partial updates never undo each other.
enum ParamField : uint32_t {
    kParamRadius = 1u << 0,
    kParamZoneDistance = 1u << 1,
    kParamOrbitRatio = 1u << 2,
    kParamEccentricity = 1u << 3,
    kParamTilt = 1u << 4,
    kParamDayLength = 1u << 5,
    kParamTidallyLocked = 1u << 6,
    kParamOceanLevel = 1u << 7,
    kParamAll = 0xFFu,
};

// Copies the masked fields of `src` onto `dst`.
PlanetParams merge_params(const PlanetParams &dst, const PlanetParams &src, uint32_t mask);

struct Command {
    CommandType type = CommandType::SetParams;
    PlanetParams params;
    uint32_t param_mask = kParamAll;
    BrushStroke brush;
    int32_t speed_index = 0;
    bool paused = false;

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
};

struct RecordedCommand {
    uint64_t tick = 0;
    Command command;
};

}  // namespace societas

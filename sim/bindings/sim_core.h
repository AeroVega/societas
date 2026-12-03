#pragma once
#include <godot_cpp/classes/ref_counted.hpp>

// Godot-facing wrapper around the sim core (sim/core). Keep it thin: convert
// types and forward calls, with no simulation logic.
class SimCore : public godot::RefCounted {
    GDCLASS(SimCore, godot::RefCounted)
protected:
    static void _bind_methods();
public:
    godot::String hello() const;
};

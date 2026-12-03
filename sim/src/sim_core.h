#pragma once
#include <godot_cpp/classes/ref_counted.hpp>

// Placeholder for the planetary simulation core.
class SimCore : public godot::RefCounted {
    GDCLASS(SimCore, godot::RefCounted)
protected:
    static void _bind_methods();
public:
    godot::String hello() const;
};

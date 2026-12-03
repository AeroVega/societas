#include "sim_core.h"
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void SimCore::_bind_methods() {
    ClassDB::bind_method(D_METHOD("hello"), &SimCore::hello);
}

String SimCore::hello() const {
    return "Hello from the Societas C++ simulation core";
}

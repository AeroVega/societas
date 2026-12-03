#include "sim_core.h"
#include "societas/grid/hex_grid.h"
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void SimCore::_bind_methods() {
    ClassDB::bind_method(D_METHOD("hello"), &SimCore::hello);
}

String SimCore::hello() const {
    return String("Societas sim core: level 6 grid has ") +
           String::num_int64(societas::HexGrid::cell_count_for_level(6)) + " cells";
}

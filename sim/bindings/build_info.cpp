// The build's commit (SConstruct writes build/gen/societas_build_info.h), so
// the title screen can show which build is running. Only this file includes
// the header: a new commit recompiles it and nothing else.
#include "build_info.h"

#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

#include "societas_build_info.h"

godot::Dictionary societas_build_info() {
    godot::Dictionary d;
    d["sha"] = godot::String(SOCIETAS_BUILD_SHA);
    d["date"] = godot::String(SOCIETAS_BUILD_DATE);
    d["dirty"] = SOCIETAS_BUILD_DIRTY != 0;
    return d;
}

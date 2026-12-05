#pragma once
#include <godot_cpp/variant/dictionary.hpp>

// {sha: "1a2b3c4", date: "2026-12-05", dirty: bool}: the commit this build
// came from, and whether tracked files had uncommitted changes.
godot::Dictionary societas_build_info();

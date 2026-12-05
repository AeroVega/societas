#!/usr/bin/env python
# Builds the C++ simulation.
#   scons                 GDExtension library for Godot (sim/core + sim/bindings)
#   scons tests           native unit tests for sim/core, no Godot involved
#                         (run build/sim_tests afterwards)
import os

env = SConscript("extern/godot-cpp/SConstruct")


def cpp_files(root):
    """All .cpp files under root, recursively (SCons Glob has no '**')."""
    found = []
    for folder, _, names in os.walk(root):
        found += [os.path.join(folder, n) for n in sorted(names) if n.endswith(".cpp")]
    return found


# sim/core is compiled once and shared by the extension and the tests.
core_env = env.Clone()
core_env.Append(CPPPATH=["sim/core/include/", "extern/"])
if not env.get("is_msvc", False):
    core_env.Append(CCFLAGS=["-Wall", "-Wextra"])
core_objects = core_env.Object(cpp_files("sim/core/src"))

# GDExtension library: core logic plus the thin Godot bindings.
ext_env = core_env.Clone()
ext_env.Append(CPPPATH=["sim/bindings/"])
library = ext_env.SharedLibrary(
    "game/bin/societas_sim{}{}".format(env["suffix"], env["SHLIBSUFFIX"]),
    source=core_objects + ext_env.Object(cpp_files("sim/bindings")),
)
Default(library)

# Native tests: core only, never linked against Godot.
test_env = core_env.Clone()
test_env.Append(CPPPATH=["extern/"])
# The core shares godot-cpp's -fno-exceptions, so REQUIRE cannot unwind a test
# case; sim/tests/main.cpp stops the whole run on a failed REQUIRE instead.
test_env.Append(CPPDEFINES=["DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS"])
tests = test_env.Program(
    "build/sim_tests",
    source=core_objects + test_env.Object(cpp_files("sim/tests")),
)
Alias("tests", tests)

# Native tests with the standard library's bounds checks on (scons
# tests_checked): slower, for hunting a bad index; separate objects.
checked_env = test_env.Clone()
checked_env.Append(CPPDEFINES=["_GLIBCXX_ASSERTIONS"])
checked_env["OBJSUFFIX"] = ".checked" + env["OBJSUFFIX"]
checked = checked_env.Program(
    "build/sim_tests_checked",
    source=checked_env.Object(cpp_files("sim/core/src")) + checked_env.Object(cpp_files("sim/tests")),
)
Alias("tests_checked", checked)

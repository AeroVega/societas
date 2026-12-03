#!/usr/bin/env python
# Builds the C++ simulation core as a Godot GDExtension.
env = SConscript("extern/godot-cpp/SConstruct")

env.Append(CPPPATH=["sim/src/"])
sources = Glob("sim/src/*.cpp")

library = env.SharedLibrary(
    "game/bin/societas_sim{}{}".format(env["suffix"], env["SHLIBSUFFIX"]),
    source=sources,
)
Default(library)

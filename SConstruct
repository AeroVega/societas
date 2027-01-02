#!/usr/bin/env python
# Builds the C++ simulation.
#   scons                 GDExtension library for Godot (sim/core + sim/bindings)
#   scons research        the headless research runner (docs/research-station.md)
#   scons tests           native unit tests for sim/core, no Godot involved
#                         (run build/sim_tests afterwards)
import os
import subprocess
import sys

# Share compiled objects across local git worktrees unless opted out or in CI
# (CI sets SCONS_CACHE explicitly in .github/workflows/ci.yml).
if os.environ.get("SCONS_CACHE") == "" or os.environ.get("SOCIETAS_NO_CACHE") == "1":
    os.environ.pop("SCONS_CACHE", None)
elif (
    "SCONS_CACHE" not in os.environ
    and not os.environ.get("GITHUB_ACTIONS")
    and not os.environ.get("CI")
):
    cache_root = os.environ.get("LOCALAPPDATA") or os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    if cache_root:
        cache_dir = os.path.join(cache_root, "societas", "scons_cache")
        try:
            os.makedirs(cache_dir, exist_ok=True)
            os.environ["SCONS_CACHE"] = cache_dir
        except OSError:
            pass

env = SConscript("extern/godot-cpp/SConstruct")


def git(*args):
    """A git command's output in the repository, or "" when git can't answer."""
    try:
        out = subprocess.run(["git", *args], capture_output=True, text=True, check=True, cwd=Dir("#").abspath)
        return out.stdout.strip()
    except Exception:
        return ""


# The build's commit, shown on the title screen so a playtest can be matched to
# its build. The header is rewritten only when the commit (or whether tracked
# files have uncommitted changes) differs, so an unchanged build stays a no-op.
def write_build_info():
    sha = git("rev-parse", "--short=7", "HEAD") or "unknown"
    date = git("log", "-1", "--format=%cs")
    dirty = 1 if git("status", "--porcelain", "--untracked-files=no") else 0
    text = (
        "#pragma once\n"
        '#define SOCIETAS_BUILD_SHA "{}"\n'
        '#define SOCIETAS_BUILD_DATE "{}"\n'
        "#define SOCIETAS_BUILD_DIRTY {}\n"
    ).format(sha, date, dirty)
    folder = os.path.join(Dir("#").abspath, "build", "gen")
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "societas_build_info.h")
    old = open(path).read() if os.path.exists(path) else ""
    if old != text:
        with open(path, "w") as f:
            f.write(text)


write_build_info()


# The technology web's data, checked and written out as tables (sim/core/src/sim/culture_web.h).
sys.path.insert(0, os.path.join(Dir("#").abspath, "tools"))
import webgen

wrong = webgen.write()
if wrong:
    print("The technology web (sim/core/data/technology.toml) has mistakes:\n  " + "\n  ".join(wrong))
    Exit(1)


def cpp_files(root):
    """All .cpp files under root, recursively (SCons Glob has no '**')."""
    found = []
    for folder, _, names in os.walk(root):
        found += [os.path.join(folder, n) for n in sorted(names) if n.endswith(".cpp")]
    return found


# sim/core is compiled once and shared by the extension and the tests.
core_env = env.Clone()
core_env.Append(CPPPATH=["sim/core/include/", "extern/", "build/gen/"])
if not env.get("is_msvc", False):
    core_env.Append(CCFLAGS=["-Wall", "-Wextra"])
core_objects = core_env.Object(cpp_files("sim/core/src"))

# GDExtension library: core logic plus the thin Godot bindings.
ext_env = core_env.Clone()
ext_env.Append(CPPPATH=["sim/bindings/", "build/gen/"])
library = ext_env.SharedLibrary(
    "game/bin/societas_sim{}{}".format(env["suffix"], env["SHLIBSUFFIX"]),
    source=core_objects + ext_env.Object(cpp_files("sim/bindings")),
)
Default(library)
Alias("extension", library)  # sprint 14: named, so one scons run can build it with the tests

# The research runner (docs/research-station.md): core only, linked statically so that the binary CI
# builds runs on a worker with no packages installed.
def write_research_info():
    commit = git("rev-parse", "HEAD")
    # Untracked sources are compiled too, so they count. No git, or no answer, is dirty.
    sources = ["sim", "extern", "SConstruct", "tools/webgen.py", "game/assets/terrain"]
    changed = git("status", "--porcelain", "--untracked-files=all", "--", *sources)
    worn = 0xCBF29CE484222325
    with open(os.path.join(Dir("#").abspath, "game", "assets", "terrain", "worn_land.bin"), "rb") as f:
        data = f.read()
    if data.startswith(b"version https://git-lfs"):
        print("game/assets/terrain/worn_land.bin is a Git LFS pointer: run git lfs pull.")
        Exit(1)
    for byte in data:
        worn = ((worn ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    text = (
        "#pragma once\n"
        '#define SOCIETAS_RESEARCH_COMMIT "{}"\n'
        "#define SOCIETAS_RESEARCH_DIRTY {}\n"
        '#define SOCIETAS_RESEARCH_PLATFORM "{}-{}"\n'
        "#define SOCIETAS_WORN_LAND_FNV 0x{:016x}ull\n"
    ).format(commit or "unknown", 1 if changed or not commit else 0, env["platform"], env["arch"], worn)
    path = os.path.join(Dir("#").abspath, "build", "gen", "societas_research_info.h")
    old = open(path).read() if os.path.exists(path) else ""
    if old != text:
        with open(path, "w") as f:
            f.write(text)


if any("research" in str(target) for target in COMMAND_LINE_TARGETS):
    write_research_info()
research_env = core_env.Clone()
research_env["LIBS"] = [lib for lib in research_env.get("LIBS", []) if "godot-cpp" not in str(lib)]
research_env.Append(LINKFLAGS=["-static"])
if env["platform"] == "windows":
    research_env.Append(LIBS=["psapi"])
research = research_env.Program(
    "build/societas_research", source=core_objects + research_env.Object(cpp_files("sim/research"))
)
Alias("research", research)

# Standalone Windows experiment. Never linked into the runner or the extension.
if "society_scale" in COMMAND_LINE_TARGETS and env["platform"] == "windows":
    SConscript("tools/research/scale/SConscript", exports="research_env core_objects")

# Native tests: core only, never linked against Godot.
test_env = core_env.Clone()
test_env["LIBS"] = [lib for lib in test_env.get("LIBS", []) if "godot-cpp" not in str(lib)]
test_env.Append(CPPPATH=["extern/"])
# The core shares godot-cpp's -fno-exceptions, so REQUIRE cannot unwind a test
# case; sim/tests/main.cpp stops the whole run on a failed REQUIRE instead.
test_env.Append(CPPDEFINES=["DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS"])
# The research runner's measurements are tested on worlds with known answers.
instruments = "sim/research/instruments"
tests = test_env.Program(
    "build/sim_tests",
    source=core_objects
    + test_env.Object(cpp_files("sim/tests"))
    + test_env.Object(instruments + ".tests$OBJSUFFIX", instruments + ".cpp"),
)
Alias("tests", tests)

# Native tests with the standard library's bounds checks on (scons
# tests_checked): slower, for hunting a bad index; separate objects.
checked_env = test_env.Clone()
checked_env.Append(CPPDEFINES=["_GLIBCXX_ASSERTIONS"])
checked_env["OBJSUFFIX"] = ".checked" + env["OBJSUFFIX"]
checked = checked_env.Program(
    "build/sim_tests_checked",
    source=checked_env.Object(cpp_files("sim/core/src") + cpp_files("sim/tests") + [instruments + ".cpp"]),
)
Alias("tests_checked", checked)

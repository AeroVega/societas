#!/usr/bin/env python3
"""Names the stack samples of the native profiler: the share of samples each
function was on the stack for (inclusive) or at the top of (self).

The samples come from the native diagnostic "where a saved world's years go"
(sim/tests/sim/save_cost_test.cpp), which writes build/samples.txt. The
normal test binary is stripped, so link an unstripped copy of the same objects
first and profile with that (from the repository root, after `scons tests`):

    objs=$(find sim/core/src sim/tests -name "*.windows.template_debug.x86_64.o")
    g++ -o build/sim_tests_prof.exe $objs -static -lpthread
    SOCIETAS_LOAD=C:/path/world.societas build/sim_tests_prof.exe \\
        -tc="where a saved world*" --no-skip
    py -3 tools/profile-samples.py build/sim_tests_prof.exe build/samples.txt

--focus=<function> keeps only the samples with that function on the stack
(its name as printed, without arguments).
"""
import argparse
import bisect
import collections
import subprocess

IMAGE_BASE = 0x140000000  # the linker's preferred base for a 64-bit executable


def short(name: str) -> str:
    """A demangled name without its argument list."""
    depth = 0
    i = 0
    while i < len(name):
        ch = name[i]
        if ch == "<":
            depth += 1
        elif ch == ">":
            depth -= 1
        elif ch == "(" and depth == 0:
            if name.startswith("(anonymous namespace)", i):
                i += len("(anonymous namespace)")
                continue
            if name.endswith("operator", 0, i):  # operator()
                i += 2
                continue
            return name[:i]
        i += 1
    return name


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("exe")
    ap.add_argument("samples")
    ap.add_argument("--focus", default="")
    ap.add_argument("--top", type=int, default=50)
    args = ap.parse_args()

    out = subprocess.run(["nm", "-C", "--defined-only", args.exe], capture_output=True, text=True, check=True).stdout
    syms = []
    for line in out.splitlines():
        parts = line.split(" ", 2)
        if len(parts) == 3 and parts[1] in "tTwW":
            syms.append((int(parts[0], 16), short(parts[2])))
    if not syms:
        raise SystemExit("no symbols: profile with an unstripped binary (see --help)")
    syms.sort()
    addrs = [a for a, _ in syms]
    last = addrs[-1] + 0x10000

    def name(pc: int) -> str:
        if pc < addrs[0] or pc > last:
            return "<system DLL: heap, waits>"
        return syms[bisect.bisect_right(addrs, pc) - 1][1]

    inclusive, top = collections.Counter(), collections.Counter()
    n = 0
    shift = 0
    with open(args.samples) as f:
        for line in f:
            if line.startswith("base"):
                shift = int(line.split()[1], 16) - IMAGE_BASE
                continue
            names = [name(int(x, 16) - shift) for x in line.split()]
            if not names or (args.focus and args.focus not in names):
                continue
            n += 1
            top[names[0]] += 1
            for x in set(names):
                inclusive[x] += 1
    print(f"{n} samples" + (f" with {args.focus} on the stack" if args.focus else ""))
    print("--- inclusive")
    for k, v in inclusive.most_common(args.top):
        print(f"{100 * v / n:5.1f}%  {k[:140]}")
    print("--- self")
    for k, v in top.most_common(args.top // 2):
        print(f"{100 * v / n:5.1f}%  {k[:140]}")


if __name__ == "__main__":
    main()

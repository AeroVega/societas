#!/usr/bin/env python3
"""Compares the measurements of two results of the same experiment, from different machines or builds.

    compare.py <a.json> <b.json> [--tolerance 0.05] [--same-commit]

A number passes when the two differ by no more than the tolerance, as a share of the larger one, or
by no more than 1. The state hash is reported and does not fail: see docs/research-station.md.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protocol


def numbers(value, at=""):
    if isinstance(value, dict):
        for key, inner in value.items():
            yield from numbers(inner, f"{at}.{key}" if at else key)
    else:
        yield at, value


def differences(a, b, tolerance):
    """(name, first, second) of every measurement beyond the tolerance. Both are checked first."""
    protocol.check_record(a)
    protocol.check_record(b)
    for key in ("experiment", "seed", "config", "horizon_years", "sample_every_years", "requested_metrics"):
        if a[key] != b[key]:
            raise protocol.Invalid(f"not the same experiment: {key} differs")
    if a["outcome"] != "completed" or b["outcome"] != "completed":
        raise protocol.Invalid("both results must be completed")
    one, two = a["metrics"]["samples"], b["metrics"]["samples"]
    out = []
    for first, second in zip(one, two):
        x, y = dict(numbers(first)), dict(numbers(second))
        for name in sorted(set(x) | set(y)):
            p, q = x.get(name, 0), y.get(name, 0)
            if abs(p - q) > max(1, tolerance * max(abs(p), abs(q))):
                out.append((f"year {first['year']:g} {name}", p, q))
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("first")
    parser.add_argument("second")
    parser.add_argument("--tolerance", type=float, default=0.05)
    parser.add_argument("--same-commit", action="store_true", help="refuse results of different source")
    args = parser.parse_args()
    try:
        a, b = protocol.read(args.first), protocol.read(args.second)
        out = differences(a, b, args.tolerance)
        if args.same_commit and a["build"]["commit"] != b["build"]["commit"]:
            raise protocol.Invalid("the results were built from different commits")
    except (protocol.Invalid, KeyError, TypeError, OSError) as error:
        print(f"compare: {error}", file=sys.stderr)
        return 2
    same = a["metrics"]["state_hash"] == b["metrics"]["state_hash"]
    print(f"state hash: {'identical' if same else 'differs'} "
          f"({a['build']['platform']} {a['metrics']['state_hash']}, {b['build']['platform']} {b['metrics']['state_hash']})")
    for name, p, q in out:
        print(f"  {name}: {p} vs {q}")
    print(f"{len(out)} measurements differ by more than {args.tolerance:.0%}")
    return 1 if out else 0


if __name__ == "__main__":
    sys.exit(main())

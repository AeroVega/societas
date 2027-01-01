"""Run the two local checkpoints at each age, with one lane per seed."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import subprocess


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def lane(seed):
    for age in args.ages:
        checkpoint = args.directory / f"s{seed}-{age}.societas"
        folder = args.directory / f"replay-{seed}-{age}"
        folder.mkdir()
        # One file per run, including the reopen without stepping. Never
        # replace a completed result with a retry.
        modes = ["reopen", "baseline", "indexed", "indexed", "baseline", "trace", "slack", "shadow"]
        expected = None
        with (folder / "checks.txt").open("x") as checks:
            original = digest(checkpoint)
            print("input", original, file=checks, flush=True)
            for i, mode in enumerate(modes):
                stem = folder / f"{i}-{mode}"
                out = stem.with_suffix(".societas")
                cmd = [str(args.exe.resolve()), str(checkpoint), "baseline" if not i else mode,
                       "0" if not i else "6", str(out)]
                with stem.with_suffix(".log").open("xb") as log:
                    subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=180)
                h = digest(out)
                print(stem.name, h, file=checks, flush=True)
                if not i and h != original:
                    print(f"{checkpoint}: bytes changed on reopen, comparing only within this replay")
                if i == 1:
                    expected = h
                if i and h != expected:
                    raise ValueError(f"changed end save: {stem}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("ages", type=int, nargs="+", choices=(500, 750, 1000))
    parser.add_argument("--exe", type=Path, default=Path("build/scale_replay.exe"))
    args = parser.parse_args()
    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lane, (7, 9)))

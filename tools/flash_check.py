"""Measures flashes in frames captured by game/scripts/playtest/flash_check.gd.

    py -3.12 tools/flash_check.py <folder> [--json <out>]
    py -3.12 tools/flash_check.py --self-test

The rule is WCAG 2.3.1's: no part of the screen may flash more than three times in any second.
A flash is a pair of opposing changes of relative luminance of a tenth of full white or more, the darker
side under 0.80, or a pair of changes to and from a saturated red; it counts where it covers a quarter of
any ten degree field of view, taken as a third of the screen's width and height.

Pixels are not required to flash together, so a shimmer of many small parts counts as well: the check is
stricter than the rule. For changes the rule lets by but a player still sees, the same count is given for
a change of 0.03 in luminance ("brightness") and of 0.04 in Oklab colour ("colour").
Exits 1 if anything fails.
"""
import argparse
import json
import pathlib
import sys

import numpy as np

LIMIT = 3  # flashes in a second


def linear(rgb8):
    c = rgb8.astype(np.float32) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def oklab(lin):
    lms = lin @ np.array([[0.4122214708, 0.2119034982, 0.0883024619], [0.5363325363, 0.6806995451, 0.2817188376],
                          [0.0514459929, 0.1073969566, 0.6299787005]], np.float32)
    return np.cbrt(lms) @ np.array([[0.2104542553, 1.9779984951, 0.0259040371], [0.7936177850, -2.4285922050, 0.7827717662],
                                    [-0.0040720468, 0.4505937099, -0.8086757660]], np.float32)


def turns(x, step, dark=None):
    """Where each pixel's value has gone `step` the other way from its last extreme: a bool per frame and pixel."""
    out = np.zeros(x.shape, bool)
    low, high = x[0].copy(), x[0].copy()
    way = np.zeros(x.shape[1:], np.int8)  # the way of the last change counted; 0 before the first
    for i in range(1, len(x)):
        now = x[i]
        low, high = np.minimum(low, now), np.maximum(high, now)
        up = (now - low >= step) & (way <= 0)
        down = (high - now >= step) & (way >= 0) & ~up
        if dark is not None:
            up &= low < dark
            down &= now < dark
        out[i] = up | down
        way = np.where(up, 1, np.where(down, -1, way)).astype(np.int8)
        turned = up | down
        # Along a rise only the top matters for the turn back, and the reverse.
        low = np.where(turned | (way < 0) & (now < low), now, low)
        high = np.where(turned | (way > 0) & (now > high), now, high)
    return out


def flashes(turned, times):
    """The most flashes in any second that at least a quarter of some field of view has, and the largest
    share of a field of view that has more than the limit."""
    h, w = turned.shape[1:]
    fh, fw = h // 3, w // 3
    counts = np.cumsum(turned, axis=0, dtype=np.int32)
    most, share, start = 0.0, 0.0, 0
    for i in range(len(times)):
        while times[i] - times[start] >= 1.0:
            start += 1
        n = counts[i] - (counts[start - 1] if start > 0 else 0)
        for k in range(1, int(n.max()) + 1):
            mask = np.zeros((h + 1, w + 1), np.int32)
            mask[1:, 1:] = np.cumsum(np.cumsum(n >= k, 0), 1)
            area = (mask[fh:, fw:] - mask[:-fh, fw:] - mask[fh:, :-fw] + mask[:-fh, :-fw]).max() / (fh * fw)
            if area >= 0.25:
                most = max(most, k / 2.0)
            if k == 2 * LIMIT + 1:
                share = max(share, float(area))
            if area < 0.25 and k > 2 * LIMIT:
                break
    return most, share


def measure(path):
    info = json.loads(path.read_text(encoding="utf-8"))
    raw = np.fromfile(path.with_suffix(".rgb"), np.uint8)
    frames = raw.reshape(-1, info["height"], info["width"], 3)
    times = info["times"]
    lin = linear(frames)
    light = lin @ np.array([0.2126, 0.7152, 0.0722], np.float32)
    general, share = flashes(turns(light, 0.10, 0.80), times)
    red = (lin[..., 0] >= 0.8 * np.maximum(lin.sum(-1), 1e-6)) * np.maximum(lin[..., 0] - lin[..., 1] - lin[..., 2], 0) * 320.0
    reds, red_share = flashes(turns(red, 20.0), times)
    seen, _ = flashes(turns(light, 0.03), times)
    lab = oklab(lin)
    colour = max(flashes(turns(lab[..., k], 0.04), times)[0] for k in (1, 2))
    # The largest swing in brightness over a field of view within a second, as a share of full white.
    h, w = light.shape[1] // 3, light.shape[2] // 3
    field = light[:, :3 * h, :3 * w].reshape(len(light), 3, h, 3, w).mean((2, 4))
    t = np.asarray(times)
    swing = max(float(np.ptp(field[np.searchsorted(t, s):i + 1], axis=0).max()) for i, s in enumerate(t - 1.0))
    return {"name": info["name"], "what": info["what"], "frames": len(times), "rate": (len(times) - 1) / max(times[-1] - times[0], 1e-9),
            "years": info["years"], "reduce_flashes": info["reduce_flashes"], "flashes": general, "red": reds,
            "past_limit": max(share, red_share), "brightness": seen, "colour": colour, "swing": swing,
            "pass": general <= LIMIT and reds <= LIMIT}


def self_test():
    """The rule on light whose flashes are known."""
    t = np.arange(180) / 60.0

    def seen(value, wide=160):
        x = np.stack([np.full((90, 160), value(v), np.float32) for v in t])
        x[:, :, wide:] = 0.3
        return flashes(turns(x, 0.10, 0.80), t)[0]

    for hz in (1, 2, 3, 4, 10, 25):
        for wave in (np.sin, lambda v: np.sign(np.sin(v))):
            assert abs(seen(lambda v: 0.3 + 0.2 * wave(2 * np.pi * hz * v + 0.1)) - hz) <= 0.5, hz
    assert seen(lambda v: 0.3 + 0.2 * np.sin(2 * np.pi * 2.7 * v)) <= LIMIT < seen(lambda v: 0.3 + 0.2 * np.sin(2 * np.pi * 4 * v))
    assert seen(lambda v: 0.3 + 0.04 * np.sin(2 * np.pi * 8 * v)) == 0           # too small a change
    assert seen(lambda v: 0.9 + 0.08 * np.sin(2 * np.pi * 8 * v)) == 0           # both sides bright
    assert seen(lambda v: 0.1 * v) <= 0.5                                         # a slow rise
    assert seen(lambda v: 0.3 + 0.2 * np.sin(2 * np.pi * 8 * v), wide=10) == 0   # under a quarter of a field of view
    print("flash check: self-test passed")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folder", type=pathlib.Path, nargs="?")
    ap.add_argument("--json", type=pathlib.Path)
    ap.add_argument("--self-test", action="store_true", help="check the rule itself on made-up light")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    if a.folder is None:
        ap.error("a folder of captured frames, or --self-test")
    rows = [measure(p) for p in sorted(a.folder.glob("*.json")) if p.with_suffix(".rgb").exists()]
    if not rows:
        sys.exit("no captured frames in %s" % a.folder)
    print("%-26s %-16s %5s %7s | %7s %5s | %10s %6s %6s |" % ("capture", "what", "fps", "years", "flashes", "red", "brightness", "colour", "swing"))
    for r in rows:
        print("%-26s %-16s %5.0f %7.2f | %7.1f %5.1f | %10.1f %6.1f %5.0f%% | %s" % (r["name"], r["what"], r["rate"], r["years"], r["flashes"],
              r["red"], r["brightness"], r["colour"], r["swing"] * 100, "pass" if r["pass"] else "FAILS over %.0f%% of a field of view" % (100 * r["past_limit"])))
    if a.json:
        a.json.write_text(json.dumps(rows, indent=1), encoding="utf-8")
    slow = [r["name"] for r in rows if r["rate"] < 25]
    if slow:
        print("Under 25 frames a second, too few to see every flash: %s" % ", ".join(slow))
    sys.exit(0 if all(r["pass"] for r in rows) else 1)


if __name__ == "__main__":
    main()

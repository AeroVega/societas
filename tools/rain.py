"""Render the rain the game plays (game/scripts/rain_sound.gd) as loops it lays over each other.

The mix Connie approved (December 24 playtest plan, 2.7): crisp single drops over a bright wash, a deep dark wash
that grows with the rain, drops that sound like what they fall on, and in heavy rain a low wind that whistles.
Each part is its own loop, and no two kinds of part are equally long, so together they do not come round again.
Every loop closes on itself: its noise is periodic and what rings past its end sounds at its start.

    py -3.12 tools/rain.py      (needs NumPy, and Blender for its Ogg writer, as tools/score.py does)
"""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import subprocess
import tempfile

import numpy as np

import score

RATE = 48000
OUT = Path(__file__).resolve().parents[1] / "game/assets/audio/rain"
TAU = 2 * np.pi
GAIN = 0.872    # one for every loop, so the parts keep the balance they were approved with
DROPS_UP = 3.0   # single drops are quiet: written this much louder, for the Ogg writer's sake. rain_sound.gd takes it back.
# How hard it rains, and how long that wash and those drops last before they repeat (s). rain_sound.gd STRENGTHS.
STRENGTHS = {"light": (0.0, 41, 29), "steady": (0.45, 43, 23), "heavy": (1.0, 47, 19)}
SURFACES = ["leaves", "fields", "water", "roofs"]
FAR_S, WIND_S = 37, 53
FAR_STRENGTH = 0.7


def noise(n, rng, low, high, tilt=0.0):
    f = np.fft.rfftfreq(n, 1 / RATE)
    f[0] = 1.0
    curve = np.exp(-(f / high) ** 2 - (low / f) ** 2) * (f / 1000.0) ** (-tilt / 6.02)
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * curve, n)
    return x / np.std(x)


def gusts(n, rng, depth):
    knots = rng.standard_normal(max(4, int(n / RATE / 1.7)))
    slow = np.interp(np.linspace(0, len(knots), n, endpoint=False), np.arange(len(knots) + 1), np.append(knots, knots[0]))
    w = np.hanning(RATE + 1)
    return np.exp(depth * np.fft.irfft(np.fft.rfft(slow) * np.fft.rfft(w / w.sum(), n), n))


def drop(kind, rng):
    """One drop landing: no two of the bank are alike."""
    t = np.arange(int(RATE * 0.09)) / RATE
    hiss = rng.standard_normal(t.size)
    if kind == "leaves":      # a tick on the leaf, and the leaf's short flap
        x = noise(t.size, rng, 1500, rng.uniform(4500, 8000)) * np.exp(-t * rng.uniform(450, 900))
        x += 0.45 * np.sin(TAU * rng.uniform(320, 900) * t) * np.exp(-t * rng.uniform(120, 260))
    elif kind == "fields":    # soft earth: dull, over at once
        x = noise(t.size, rng, 250, rng.uniform(1100, 2600)) * np.exp(-t * rng.uniform(260, 520))
        x += 0.5 * np.sin(TAU * rng.uniform(110, 240) * t) * np.exp(-t * rng.uniform(90, 170))
    elif kind == "water":     # a click, then the bubble it traps, rising a little
        f = rng.uniform(900, 4200)
        late = np.clip(t - rng.uniform(0.004, 0.014), 0, None)
        x = 0.25 * hiss * np.exp(-t * 1500)
        x += np.sin(TAU * f * (late + rng.uniform(1.5, 5) * late ** 2)) * np.exp(-late * f * 0.035) * (late > 0)
    else:                     # thatch and boards: a knock with some wood in it
        x = 0.7 * noise(t.size, rng, 400, rng.uniform(1800, 3600)) * np.exp(-t * rng.uniform(300, 600))
        for _ in range(3):
            x += 0.4 * np.sin(TAU * rng.uniform(180, 760) * t) * np.exp(-t * rng.uniform(70, 150))
    return x / np.sqrt(np.sum(x * x))


def drops(n, rng, kind, rate):
    """Drops at random moments, from all round: a few close and loud, most farther and faint."""
    out = np.zeros((2, n))
    kinds = round(28 * n / RATE / 13)
    for _ in range(kinds):
        kernel = np.fft.rfft(drop(kind, rng), n)
        hits = np.zeros((2, n))
        count = rng.poisson(rate * n / RATE / kinds)
        at = rng.integers(0, n, count)
        loud = np.minimum(rng.pareto(2.2, count) + 0.12, 5.0)
        side = rng.uniform(0.15, 0.85, count)
        np.add.at(hits[0], at, loud * np.cos(side * np.pi / 2))
        np.add.at(hits[1], at, loud * np.sin(side * np.pi / 2))
        for c in (0, 1):
            out[c] += np.fft.irfft(np.fft.rfft(hits[c]) * kernel, n)
    return out


def wash(seconds, rng, strength, near=True):
    """The body of the rain. The dark wash carries the weight, more of it the harder it rains; the bright one keeps it wet."""
    n = RATE * seconds
    out = np.zeros((2, n))
    for share, tilt, top in [(0.95, 3.0, 9000.0), (0.45 + 0.35 * strength, 5.5, 4200.0)]:
        top = top if near else 1100.0
        out += share * (0.030 + 0.085 * strength) * np.stack([noise(n, rng, 110, top, tilt) for _ in range(2)])
    out += (0.010 + 0.046 * strength ** 1.3) * np.stack([noise(n, rng, 38, 210) for _ in range(2)])
    return out * gusts(n, rng, 0.10 + 0.32 * strength) * (1.0 if near else 0.6)


def falling(seconds, rng, strength, kind):
    n = RATE * seconds
    out = drops(n, rng, kind, 26.0 * 30.0 ** strength) * 0.15 / (1.0 + 1.7 * strength)
    # The few that strike close by, heard one at a time against whatever they fall on.
    return out + drops(n, rng, kind, 9.0 + 22.0 * strength) * 0.10


def wind(seconds, rng):
    """Fast wind: low whistles that climb and swell with each gust, over its roar."""
    n = RATE * seconds
    force = gusts(n, rng, 0.55)
    force = np.clip(force / np.mean(force), 0.3, 2.2)
    out = np.zeros((2, n))
    for tone, loud, side in [(196.0, 1.0, 0.35), (287.0, 0.62, 0.7), (418.0, 0.30, 0.5)]:
        climb = tone * force ** 0.42 * (1.0 + 0.035 * noise(n, rng, 0.1, 0.7))
        phase = np.cumsum(TAU * climb / RATE)
        phase *= round(phase[-1] / TAU) * TAU / phase[-1]       # whole turns, so that it meets itself
        # A narrow band of air, not a pure tone: it wavers in strength and pitch as a gap in the eaves does.
        air = noise(n, rng, 0.2, 3.5) * np.cos(phase) + noise(n, rng, 0.2, 3.5) * np.sin(phase)
        air *= loud * force ** 2.6 * (0.6 + 0.4 * np.clip(gusts(n, rng, 0.8) - 0.4, 0, 2))
        out += np.stack([np.cos(side * np.pi / 2) * air, np.sin(side * np.pi / 2) * air])
    roar = np.stack([noise(n, rng, 50, 330, 3.0) for _ in range(2)]) * force ** 1.6
    return 0.085 * out + 0.022 * roar


def loop(name):
    rng = np.random.default_rng(score.o.zlib.crc32(name.encode()))
    part, *rest = name.split("_")
    if part == "wind":
        return wind(WIND_S, rng)
    if part == "far":
        return wash(FAR_S, rng, FAR_STRENGTH, False)
    strength, wash_s, drops_s = STRENGTHS[rest[-1]]
    return wash(wash_s, rng, strength) if part == "wash" else falling(drops_s, rng, strength, rest[0])


def render(job):
    name, folder = job
    a = loop(name) * GAIN
    a = a * DROPS_UP if name.startswith("drops") else np.tanh(a)
    score._write(Path(folder) / (name + ".wav"), a, RATE)
    return "%-20s %2.0f s  peak %.2f  rms %.3f" % (name, a.shape[1] / RATE, np.abs(a).max(), np.sqrt(np.mean(a * a)))


def main():
    names = ["wind", "far"] + ["wash_" + s for s in STRENGTHS] + ["drops_%s_%s" % (k, s) for k in SURFACES for s in STRENGTHS]
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as folder, ProcessPoolExecutor(6) as pool:
        for line in pool.map(render, [(name, folder) for name in names]):
            print(line, flush=True)
        score.encode([(Path(folder) / (name + ".wav"), OUT / (name + ".ogg")) for name in names], RATE)


if __name__ == "__main__":
    main()

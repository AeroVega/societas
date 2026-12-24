"""Render rain for Connie to choose from (December 24 playtest plan, 2.7). Nothing here is in the game yet.

Three characters, each heard twice: by strength (light, steady, heavy, then far off) and by what it falls on
(leaves, fields, water, roofs). Every drop is placed at random and the wash is fresh noise, so no stretch comes
round again. Run with Python 3 and NumPy: py -3.12 tools/rain_samples.py [out dir, build/rain-samples by default].
"""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import sys
import wave

import numpy as np

RATE = 48000
PART = 11.0     # seconds of each strength or surface
JOIN = 2.0      # crossfade between them
TAU = 2 * np.pi
STRENGTHS = [("light", 1.0, 0.0), ("steady", 1.0, 0.45), ("heavy", 1.0, 1.0), ("far", 0.0, 0.7)]
SURFACES = ["leaves", "fields", "water", "roofs"]
# drops: how loud single drops stand over the wash; tilt: how fast the wash darkens (dB an octave);
# top: where it is cut (Hz); body: low weight; gust: how much the wind swells it.
LOOKS = {
    "a_close_drops": {"drops": 1.0, "tilt": 3.0, "top": 9000.0, "body": 0.25, "gust": 0.10},
    "b_soft_wash": {"drops": 0.38, "tilt": 5.5, "top": 4200.0, "body": 0.35, "gust": 0.16},
    "c_open_weather": {"drops": 0.62, "tilt": 4.2, "top": 6500.0, "body": 0.95, "gust": 0.42},
}


def noise(n, rng, low, high, tilt=0.0):
    f = np.fft.rfftfreq(n, 1 / RATE)
    f[0] = 1.0
    curve = np.exp(-(f / high) ** 2 - (low / f) ** 2) * (f / 1000.0) ** (-tilt / 6.02)
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * curve, n)
    return x / np.std(x)


def gusts(n, rng, depth):
    knots = rng.standard_normal(max(4, int(n / RATE / 1.7)) + 3)
    slow = np.interp(np.linspace(0, len(knots) - 1, n), np.arange(len(knots)), knots)
    w = np.hanning(RATE + 1)
    size = n + w.size
    smooth = np.fft.irfft(np.fft.rfft(slow, size) * np.fft.rfft(w / w.sum(), size), size)[RATE // 2:RATE // 2 + n]
    return np.exp(depth * smooth)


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
    size = n + int(RATE * 0.09)
    each = rate * n / RATE / 28
    for _ in range(28):
        kernel = np.fft.rfft(drop(kind, rng), size)
        hits = np.zeros((2, size))
        count = rng.poisson(each)
        at = rng.integers(0, n, count)
        loud = np.minimum(rng.pareto(2.2, count) + 0.12, 5.0)
        side = rng.uniform(0.15, 0.85, count)
        np.add.at(hits[0], at, loud * np.cos(side * np.pi / 2))
        np.add.at(hits[1], at, loud * np.sin(side * np.pi / 2))
        for c in (0, 1):
            out[c] += np.fft.irfft(np.fft.rfft(hits[c]) * kernel, size)[:n]
    return out


def rain(look, rng, near, strength, kind):
    n = int(RATE * (PART + JOIN))
    swell = gusts(n, rng, look["gust"])
    top = look["top"] if near > 0 else 1100.0
    if kind == "water":
        top *= 0.8
    both = noise(n, rng, 160, top, look["tilt"])
    out = np.stack([0.55 * both + 0.83 * noise(n, rng, 160, top, look["tilt"]) for _ in range(2)])
    out *= 0.030 + 0.085 * strength
    out += look["body"] * (0.010 + 0.050 * strength) * np.stack([noise(n, rng, 45, 260) for _ in range(2)])
    out *= swell
    if near > 0:
        d = drops(n, rng, kind, 26.0 * 30.0 ** strength)
        out += d * look["drops"] * 0.16 / (1.0 + 2.0 * strength)
    return out if near > 0 else out * 0.6


def join(parts):
    j, step = int(RATE * JOIN), int(RATE * PART)
    out = np.zeros((2, step * len(parts) + j))
    fade = np.sin(np.linspace(0, np.pi / 2, j))
    for i, p in enumerate(parts):
        p = p.copy()
        p[:, :j] *= fade
        p[:, -j:] *= fade[::-1]
        out[:, i * step:i * step + p.shape[1]] += p
    return out


def save(path, stereo, gain):
    a = np.tanh(stereo.T * gain)
    with wave.open(str(path), "wb") as out:
        out.setparams((2, 2, RATE, 0, "NONE", "PCM"))
        out.writeframes(np.round(a * 32000).astype("<i2").tobytes())
    print("%s  %.0f s  peak %.2f  rms %.3f" % (path.name, len(a) / RATE, np.abs(a).max(), np.sqrt(np.mean(a * a))))


def render(job):
    where, i, name = job
    look = LOOKS[name]
    rng = np.random.default_rng(2412 + i)
    strength = join([rain(look, rng, near, s, "fields") for _, near, s in STRENGTHS])
    surface = join([rain(look, rng, 1.0, 0.4, kind) for kind in SURFACES])
    # One gain for both, so the strengths keep their distance from each other.
    gain = 0.10 / np.sqrt(np.mean(strength ** 2))
    save(where / ("%s_strength.wav" % name), strength, gain)
    save(where / ("%s_surfaces.wav" % name), surface, gain)


def main():
    where = Path(sys.argv[1] if len(sys.argv) > 1 else "build/rain-samples")
    where.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(len(LOOKS)) as pool:
        list(pool.map(render, [(where, i, name) for i, name in enumerate(LOOKS)]))


if __name__ == "__main__":
    main()

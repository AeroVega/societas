"""Render the rimbore's call (game/assets/audio/legends/rimbore.ogg): a long, rising whistle through the blowhole,
then a knock on the ice, ringing off over the floes.

It is synthesised here; the other beasts' calls were made from recorded sound effects.

    py -3.12 tools/rimbore_call.py      (needs NumPy, and Blender for its Ogg writer, as tools/score.py does)
"""
from pathlib import Path
import tempfile

import numpy as np

import score

RATE = 32000      # as the other beasts' calls
SECONDS = 10.0
OUT = Path(__file__).resolve().parents[1] / "game/assets/audio/legends/rimbore.ogg"
TAU = 2 * np.pi


def band(n, rng, low, high):
    f = np.fft.rfftfreq(n, 1 / RATE)
    f[0] = 1.0
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * np.exp(-(f / high) ** 4 - (low / f) ** 4), n)
    return x / np.std(x)


def ramp(t, a, b):
    k = np.clip((t - a) / (b - a), 0.0, 1.0)
    return k * k * (3.0 - 2.0 * k)


def whistle(t, rng, pitch):
    """Air driven through a passage the size of a tunnel: a breathy tone that climbs, with its own rough edge."""
    n = t.size
    rise = ramp(t, 0.15, 4.4)
    f = pitch * (150.0 + 130.0 * rise + 330.0 * rise ** 2.4) * (1.0 + 0.012 * np.sin(TAU * 4.3 * t) * ramp(t, 1.2, 3.0))
    f *= 1.0 + 0.006 * band(n, rng, 1.0, 9.0)
    phase = TAU * np.cumsum(f) / RATE
    tone = np.sin(phase) + 0.34 * np.sin(2 * phase + 0.6) + 0.13 * np.sin(3 * phase + 1.9) + 0.30 * np.sin(0.5 * phase)
    # breath that follows the note: noise carried on it
    air = (band(n, rng, 0.0, 90.0) * np.sin(phase) + band(n, rng, 0.0, 140.0) * np.cos(phase)) * 0.42
    flutter = 1.0 + 0.10 * band(n, rng, 4.0, 22.0)
    swell = ramp(t, 0.1, 1.3) * (0.55 + 0.45 * ramp(t, 1.0, 3.9)) * (1.0 - ramp(t, 4.25, 4.95))
    puff = band(n, rng, 200.0, 1500.0) * ramp(t, 0.0, 0.08) * np.exp(-np.clip(t - 0.08, 0, None) * 4.5)      # the breath let go
    hiss = band(n, rng, 500.0, 2200.0) * swell * 0.018
    return (tone * flutter + air) * swell * 0.60 + puff * 0.22 + hiss


def knock(t, rng, at, size):
    """A plated head against the underside of the ice: a deep blow, the crack of it, and the floe ringing."""
    late = t - at
    on = (late >= 0).astype(float)
    late = np.clip(late, 0, None)
    n = t.size
    blow = np.sin(TAU * np.cumsum(46.0 + 52.0 * np.exp(-late * 16.0)) / RATE) * np.exp(-late * 5.2) * 1.5
    blow += 0.7 * band(n, rng, 40.0, 320.0) * np.exp(-late * 14.0)
    crack = band(n, rng, 900.0, 6500.0) * np.exp(-late * 55.0) * 0.55
    ring = np.zeros(n)
    for f, loud, fade in ((212.0, 0.50, 4.0), (357.0, 0.36, 5.5), (611.0, 0.22, 7.0), (988.0, 0.13, 10.0), (1530.0, 0.08, 14.0)):
        ring += loud * np.sin(TAU * f * late * (1.0 + rng.uniform(-0.02, 0.02))) * np.exp(-late * fade)
    splits = np.zeros(n)      # small cracks running away from it
    for k in range(14):
        when = 0.05 + 1.3 * rng.random() ** 1.7
        since = np.clip(late - when, 0, None)
        splits += band(n, rng, 800.0, 3600.0) * np.exp(-since * rng.uniform(90, 220)) * (late >= when) * 0.12 * (1.0 - when / 1.6)
    return size * on * (blow + crack + ring + splits)


def over_the_ice(dry, rng):
    """Flat ice and open air: a few slaps off far floes, and a thin cold tail."""
    out = np.zeros((2, dry.size))
    n = 2 * dry.size
    spectrum = np.fft.rfft(dry, n)
    for side in range(2):
        length = int(3.2 * RATE)
        t = np.arange(length) / RATE
        tail = band(length, rng, 120.0, 2400.0) * np.exp(-t * 2.1) * ramp(t, 0.02, 0.25)
        tail *= 0.20 / np.sqrt(np.sum(tail * tail))
        echoes = np.zeros(length)
        echoes[0] = 1.0
        for when, loud in ((0.43, 0.20), (0.97, 0.12), (1.71, 0.07)):
            echoes[int((when + rng.uniform(-0.05, 0.05)) * RATE)] = loud
        out[side] = np.fft.irfft(spectrum * np.fft.rfft(echoes + tail, n), n)[:dry.size]
    return out


def main():
    rng = np.random.default_rng(74)
    t = np.arange(int(SECONDS * RATE)) / RATE
    dry = whistle(t, rng, 1.0) + knock(t, rng, 5.75, 1.0) + knock(t, rng, 6.85, 0.34)
    stereo = over_the_ice(dry, rng)
    stereo *= 1.0 - ramp(t, SECONDS - 0.8, SECONDS - 0.05)
    stereo = np.tanh(stereo / np.abs(stereo).max() * 1.5)      # the blow held back, so the whistle is not lost beside it
    stereo *= 0.88 / np.abs(stereo).max()
    with tempfile.TemporaryDirectory() as folder:
        wav = Path(folder) / "rimbore.wav"
        score._write(wav, stereo, RATE)
        score.encode([(wav, OUT)], RATE)
    print(f"wrote {OUT} (peak {np.abs(stereo).max():.2f}, rms {np.sqrt(np.mean(stereo ** 2)):.3f})")


if __name__ == "__main__":
    main()

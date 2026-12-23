"""Render Societas' original stereo instruments and seamless environmental beds.

Run with Python 3 and NumPy. No samples or network required. Godot imports
the resulting 24 kHz PCM files. The score itself lives in soundscape.gd.
"""
from pathlib import Path
import wave

import numpy as np

RATE = 24000
ROOT = Path(__file__).resolve().parents[1] / "game/assets/audio"
RNG = np.random.default_rng(81861)
TAU = 2 * np.pi


def clock(seconds):
    return np.arange(round(RATE * seconds)) / RATE


def band(t, low, high, rng=RNG):
    freq = np.fft.rfftfreq(t.size, 1 / RATE)
    curve = np.exp(-((freq / high) ** 2 + (low / (freq + 0.001)) ** 2))
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(t.size)) * curve, n=t.size)
    return x / np.std(x)


def save(name, stereo, rms, attack=False):
    a = np.column_stack(stereo)
    a -= a.mean(axis=0)
    a *= min(rms / np.sqrt(np.mean(a * a)), 0.83 / np.max(np.abs(a)))
    if attack:
        a[:32] *= np.linspace(0, 1, 32)[:, None]
        a[-4800:] *= np.linspace(1, 0, 4800)[:, None]
    with wave.open(str(ROOT / (name + ".wav")), "wb") as out:
        out.setparams((2, 2, RATE, 0, "NONE", "PCM"))
        out.writeframes(np.round(a * 32767).astype("<i2").tobytes())
    print(name, "peak %.3f RMS %.3f" % (np.max(np.abs(a)), np.sqrt(np.mean(a * a))))


def room(dry):
    # Short early reflections, then two slightly different diffuse tails.
    tail = clock(1.9)
    for side in [0, 1]:
        impulse = band(tail, 110, 2700) * np.exp(-tail * 3.25)
        impulse[:700] = 0
        impulse *= 0.33 / np.linalg.norm(impulse)
        for delay, gain in [(0.026, 0.15), (0.053, -0.11), (0.131, 0.074)]:
            impulse[round(RATE * delay) + side * 59] += gain
        n = dry.size + tail.size
        wet = np.fft.irfft(np.fft.rfft(dry, n) * np.fft.rfft(impulse, n), n)
        yield dry + wet[:dry.size]


def instruments():
    # Each strike is tuned to D4. Two strings beat slowly out of unison.
    t = clock(5)
    f = 293.664768
    pluck = np.zeros_like(t)
    for detune in [0.999, 1.001]:
        for k in range(1, 12):
            partial = f * k * np.sqrt(1 + 0.00023 * k * k) * detune
            amp = np.sin(k * 0.73) / k ** 1.28
            pluck += amp * np.sin(TAU * partial * t) * np.exp(-t * (1.15 + 0.55 * k))
    pluck += band(t, 800, 5000) * 0.06 * np.exp(-t * 80)
    save("gut", list(room(pluck * (1 - np.exp(-t * 260)))), 0.105, True)

    t = clock(4.8)
    breath = band(t, 1, 11)
    vibrato = 0.0028 * np.sin(TAU * 4.65 * t) * (1 - np.exp(-2 * t))
    phase = np.cumsum(TAU * f / RATE * (1 + vibrato - 0.022 * np.exp(-t * 24) + 0.0018 * breath))
    reed = np.sin(phase) + 0.105 * np.sin(2 * phase) + 0.14 * np.sin(3 * phase)
    reed += 0.055 * band(t, 490, 2200)
    env = (1 - np.exp(-t * 5.0)) * np.exp(-0.28 * t - (t / 2.2) ** 5) * (1 + 0.055 * breath)
    save("reed", list(room(reed * env)), 0.13, True)

    t = clock(4.2)
    bell = np.zeros_like(t)
    for ratio, gain, decay in [(1, 1, 1.55), (2.014, .38, 2), (2.82, .17, 3), (4.12, .09, 6), (6.1, .03, 9)]:
        bell += gain * np.sin(TAU * f * ratio * t) * np.exp(-decay * t)
    save("clay", list(room(bell * (1 - np.exp(-t * 76)))), 0.098, True)


def beds():
    t = clock(13)
    slow = 0.57 + 0.20 * np.cos(TAU * t / 13) + 0.11 * np.sin(TAU * 3 * t / 13)
    air = band(t, 80, 330)
    save("wind", [slow * (.56 * air + .65 * band(t, 85, 420) + .13 * band(t, 880, 2700) * slow)
                  for _ in range(2)], .112)
    t = clock(9)
    rain = []
    for _ in range(2):
        a = .6 * band(t, 140, 780) + .25 * band(t, 850, 6000)
        # Scattered drops on roofs and leaves over the steady hiss.
        d = clock(.056)
        for _ in range(810):
            offset = RNG.integers(t.size)
            drop = np.exp(-100 * d) * np.sin(TAU * RNG.uniform(450, 2400) * d * (1 + 4 * d))
            a[(offset + np.arange(d.size)) % t.size] += RNG.uniform(.25, 2.6) * drop
        rain.append(a)
    save("rain", rain, .108)
    t = clock(8)
    fire = []
    for _ in range(2):
        a = .55 * band(t, 75, 460) + .15 * band(t, 1000, 3400)
        d = clock(.095)
        for _ in range(132):
            offset = RNG.integers(t.size)
            pop = band(d, 300, RNG.uniform(1100, 5800)) * np.exp(-RNG.uniform(60, 380) * d)
            a[(offset + np.arange(d.size)) % t.size] += RNG.uniform(.07, 2.9) * pop
        fire.append(a)
    save("embers", fire, .08)


def strings(t, notes, rng, drift, periodic=0.0):
    """A wide, slow choir of saw-like partials: the opening's pad. A periodic one closes on
    itself after `periodic` seconds."""
    sides = []
    for _ in range(2):
        a = np.zeros_like(t)
        for note, gain in notes:
            f = 440 * 2 ** ((note - 69) / 12)
            for _ in range(5):
                near = f * (1 + rng.uniform(-drift, drift))
                for k in range(1, 9):
                    if near * k > 3200:
                        break
                    p = near * k
                    if periodic:
                        p = round(p * periodic) / periodic
                    a += gain / k ** 1.75 * np.sin(TAU * (p * t + rng.random()))
        sides.append(a / 5)
    return sides


def opening():
    """What the title, the making of the planet and its reveal are heard with. The arrival's
    chord is the fire's own three notes (D, A, D) with the ninth over them."""
    rng = np.random.default_rng(4567)

    # Under the title: one breath in three, closing on itself.
    span = 24
    t = clock(span)
    pads = []
    low = strings(t, [(38, 1.0), (45, .55), (50, .30)], rng, .0016, span)
    high = strings(t, [(57, .30), (62, .22), (64, .16), (69, .10)], rng, .0022, span)
    for side in range(2):
        breath = .5 + .5 * np.sin(TAU * (t / span * 2 + .25 * side))
        gleam = .5 - .5 * np.cos(TAU * (t / span * 3 + .33 * side))
        dust = band(t, 40, 130, rng) * .20 + band(t, 900, 2600, rng) * .010 * gleam
        pads.append(low[side] * (.72 + .28 * breath) + high[side] * gleam ** 1.5 + dust)
    save("nebula", pads, .085)

    # A great body coming in: ten seconds up to the blow, and gone just after it.
    t = clock(11)
    x = np.clip(t / 10, 0, 1)
    rise = x ** 3.2 * np.where(t > 10, np.exp(-(t - 10) * 9), 1)
    swell = []
    glide = TAU * np.cumsum(36.7 * 2 ** (x ** 2 * 1.0)) / RATE
    for side in range(2):
        a = .9 * np.sin(glide + side * .4) + .45 * np.sin(2.003 * glide) + .22 * np.sin(3.01 * glide + side)
        a += .55 * band(t, 60, 340, rng) * x + .30 * band(t, 380, 2300, rng) * x ** 3
        a *= 1 + .22 * np.sin(TAU * np.cumsum(2.2 + 9 * x ** 2) / RATE)
        swell.append(a * rise)
    save("swell", swell, .13, True)

    # The blow: a deep drop, the crust breaking, and what was thrown up falling back.
    t = clock(9)
    drop = TAU * np.cumsum(27 + 74 * np.exp(-t * 7.5)) / RATE
    impact = []
    crackle = clock(.09)
    for side in range(2):
        a = 1.9 * np.sin(drop) * np.exp(-t * .95) + .7 * np.sin(2.02 * drop + side) * np.exp(-t * 2.2)
        a += 1.5 * band(t, 30, 210, rng) * (np.exp(-t * .75) * (1 - np.exp(-t * 26)))
        a += 1.1 * band(t, 180, 1500, rng) * np.exp(-t * 7) + .30 * band(t, 220, 900, rng) * np.exp(-t * 1.3)
        for _ in range(240):
            at = int(RATE * (.12 + rng.exponential(1.5)))
            if at + crackle.size < t.size:
                size = rng.uniform(.05, .8) * np.exp(-at / RATE * .55)
                a[at:at + crackle.size] += size * band(crackle, 120, rng.uniform(500, 2400), rng) * np.exp(-crackle * rng.uniform(45, 160))
        impact.append(np.tanh(a * .62) * np.minimum(1, (9 - t) / 2.0))
    save("impact", impact, .16, True)

    # The planet is there: the chord opens from below and rests.
    t = clock(16)
    chord = [np.zeros_like(t), np.zeros_like(t)]
    for i, (note, gain) in enumerate([(38, .9), (45, .6), (50, .6), (57, .5), (62, .42), (66, .24), (69, .26), (76, .13)]):
        enter = i * .34
        env = np.clip((t - enter) / (1.9 + .1 * i), 0, 1) ** 1.6 * np.exp(-np.maximum(t - 7.5, 0) * .42)
        for side, a in enumerate(strings(t, [(note, gain)], rng, .0021)):
            chord[side] += a * env
    wide = [list(room(c))[i] for i, c in enumerate(chord)]
    save("arrival", wide, .115, True)


if __name__ == "__main__":
    instruments()
    beds()
    opening()

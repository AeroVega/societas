"""Render Societas' original stereo instruments and seamless environmental beds.

Run with Python 3 and NumPy. No samples or network required. Godot imports
the resulting 24 kHz PCM files. The score is tools/score.py; soundscape.gd plays both.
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
    """What lies under the title and the making of the planet: the dust, what is coming, and the
    blows. The music over it is tools/score.py's."""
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


def ages():
    """The age of life (scripts/life): the sea from its shore and from under it, going through its
    surface, and stone on stone."""
    rng = np.random.default_rng(2718)

    # Two sets of waves that come in and draw back, closing on themselves after the clip.
    span = 18
    t = clock(span)
    surf = []
    for side in range(2):
        a = .16 * band(t, 60, 300, rng)
        for every, at, size in [(6.0, .8 + .5 * side, 1.0), (4.5, 2.9 - .4 * side, .55)]:
            x = ((t - at) % every) / every
            come = np.clip(x / .30, 0, 1) ** 2.2 * np.exp(-np.clip(x - .30, 0, 1) * 5.5) * np.clip((1 - x) / .12, 0, 1)
            draw = np.clip((x - .34) / .16, 0, 1) * np.exp(-np.clip(x - .50, 0, 1) * 7.0) * np.clip((1 - x) / .12, 0, 1)
            a += size * (1.0 * come * band(t, 120, 900, rng) + .52 * come ** 1.6 * band(t, 700, 4200, rng) + .20 * draw * band(t, 2200, 7000, rng))
        surf.append(a)
    save("surf", surf, .085)

    # Under it everything is low and near, and now and then something rises.
    span = 15
    t = clock(span)
    b = clock(.16)
    under = []
    for side in range(2):
        slow = .75 + .25 * np.sin(TAU * (t / span * 2 + .3 * side))
        a = slow * (1.0 * band(t, 25, 110, rng) + .26 * band(t, 90, 330, rng))
        for _ in range(8):
            start, first = rng.uniform(0, span), rng.uniform(300, 560)
            for k in range(rng.integers(1, 5)):
                f = first * rng.uniform(.80, 1.25)
                at = int(RATE * (start + k * rng.uniform(.07, .24))) % t.size
                bubble = np.sin(TAU * f * (b + .30 * b * b)) * np.exp(-b * 38) * (1 - np.exp(-b * 300))
                a[(at + np.arange(b.size)) % t.size] += rng.uniform(.04, .18) * bubble
        under.append(a)
    save("under", under, .085)

    # Through the surface: the slap, the air that goes down too, and the quiet that closes over it.
    t = clock(3.4)
    plunge = []
    for side in range(2):
        a = 1.5 * band(t, 180, 1900, rng) * np.exp(-t * 15) + .9 * band(t, 60, 420, rng) * np.exp(-t * 4.2)
        a += .72 * np.sin(TAU * np.cumsum(46 + 52 * np.exp(-t * 7)) / RATE) * np.exp(-t * 3.2) * (1 - np.exp(-t * 90))
        a += .50 * band(t, 140, 800, rng) * np.exp(-t * 2.1) * (1 - np.exp(-t * 7))
        for _ in range(150):
            at = int(RATE * (.05 + rng.exponential(.42)))
            if at + b.size < t.size:
                f = rng.uniform(300, 1500)
                a[at:at + b.size] += rng.uniform(.03, .15) * np.exp(-at / RATE * 2.0) * np.sin(TAU * f * (b + .30 * b * b)) * np.exp(-b * rng.uniform(40, 90))
        plunge.append(a * np.minimum(1, (3.4 - t) / .8))
    save("plunge", plunge, .12, True)

    # One stone struck on another: the click, two short rings that do not agree, a flake falling.
    t = clock(.9)
    dry = band(t, 1500, 7500, rng) * np.exp(-t * 260) * 1.5
    dry += 1.5 * band(t, 450, 1700, rng) * np.exp(-t * 130)
    for f, gain, decay in [(1830, .50, 150), (2710, .44, 185), (4120, .34, 210), (640, .5, 95)]:
        dry += gain * np.sin(TAU * f * t + rng.random()) * np.exp(-t * decay)
    for at, gain in [(.21, .16), (.29, .10), (.34, .06)]:
        k = int(RATE * at)
        dry[k:] += gain * band(t, 2600, 8000, rng)[:t.size - k] * np.exp(-t[:t.size - k] * 210)
    save("knap", list(room(dry * (1 - np.exp(-t * 2600)))), .05, True)

    # What sweeps over the picture between the planet and a close view: air, from one side to the other.
    t = clock(2.2)
    rise = np.exp(-((t - .62) / np.where(t < .62, .30, .52)) ** 2)
    low, high = band(t, 90, 520, rng), band(t, 600, 3400, rng)
    grain = .7 + .3 * band(t, 3, 14, rng) / 2
    sweep = []
    for side in range(2):
        across = np.clip((t - .15) / 1.1, 0, 1)
        gain = np.sqrt(across if side else 1 - across) * .8 + .35
        sweep.append(rise * gain * grain * (.85 * low + .42 * high * rise + .10 * band(t, 200, 2600, rng)))
    save("sweep", sweep, .07, True)


if __name__ == "__main__":
    instruments()
    beds()
    opening()
    ages()

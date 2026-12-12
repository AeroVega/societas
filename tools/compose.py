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


def band(t, low, high):
    freq = np.fft.rfftfreq(t.size, 1 / RATE)
    curve = np.exp(-((freq / high) ** 2 + (low / (freq + 0.001)) ** 2))
    x = np.fft.irfft(np.fft.rfft(RNG.standard_normal(t.size)) * curve, n=t.size)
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


if __name__ == "__main__":
    instruments()
    beds()

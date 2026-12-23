"""The orchestra Societas' score is played by: every sound is computed here, from no recording.

A string section is many players. Each one bows a string of their own, slightly out of tune and
time with the rest, with their own vibrato, and all of them are heard through the wood of the
instrument and then through one hall. The plucked gut, the reed and the clay bell are the ones
the game has always had (tools/compose.py), played at each note's true pitch.

tools/score.py says what is played. Only NumPy is needed.
"""
import zlib

import numpy as np

RATE = 44100
TAU = 2 * np.pi
CYCLE = 4096


def hz(note: float) -> float:
    return 440.0 * 2.0 ** ((note - 69) / 12)


def clock(seconds: float) -> np.ndarray:
    return np.arange(round(RATE * seconds)) / RATE


def seeded(*what) -> np.random.Generator:
    """The same note is always played the same way, on every machine and in any order."""
    return np.random.default_rng(zlib.crc32(repr(what).encode()))


def wander(n: int, every: float, rng) -> np.ndarray:
    """A slow, smooth, random line of about unit size: a hand is never quite still."""
    points = rng.standard_normal(int(n / RATE / every) + 4)
    x = np.arange(n) / (RATE * every)
    i = x.astype(int)
    u = x - i
    u = u * u * (3 - 2 * u)
    return points[i] * (1 - u) + points[i + 1] * u


def cycle(partials: np.ndarray) -> np.ndarray:
    """One turn of a wave with these partials, of unit loudness, for reading at any speed."""
    spectrum = np.zeros(CYCLE // 2 + 1, complex)
    spectrum[1:len(partials) + 1] = -1j * partials
    wave = np.fft.irfft(spectrum, CYCLE)
    wave /= np.sqrt(np.mean(wave ** 2))
    return np.append(wave, wave[0])


def read(wave: np.ndarray, turns: np.ndarray) -> np.ndarray:
    x = (turns % 1.0) * CYCLE
    i = x.astype(int)
    return wave[i] + (wave[i + 1] - wave[i]) * (x - i)


def envelope(t: np.ndarray, length: float, attack: float, release: float, arc) -> np.ndarray:
    """How loud a held note is: it speaks, moves from arc[0] through arc[1] to arc[2], and lets go."""
    rise = 0.5 - 0.5 * np.cos(np.pi * np.clip(t / attack, 0, 1))
    fall = 0.5 + 0.5 * np.cos(np.pi * np.clip((t - length) / release, 0, 1))
    x = np.clip(t / max(length, 1e-3), 0, 1)
    return rise * fall * np.interp(x, [0, 0.5, 1], arc)


# --- Held notes ------------------------------------------------------------------------

# How each section sounds: players; how wide they sit and where (left -1 to right 1); how far out
# of tune (cents) and time (seconds) they are; vibrato (turns a second, cents); how the partials
# fall off when played softly and strongly; the breath of the bow.
VOICES = {
    "violins":  dict(players=9, at=-0.45, wide=0.40, tune=6.0, late=0.045, vib=(5.5, 14), slope=(2.05, 1.40), comb=0.115, noise=0.030),
    "seconds":  dict(players=7, at=-0.10, wide=0.35, tune=6.5, late=0.050, vib=(5.3, 13), slope=(2.15, 1.55), comb=0.130, noise=0.028),
    "violas":   dict(players=6, at=0.25, wide=0.30, tune=6.0, late=0.050, vib=(5.0, 13), slope=(2.05, 1.50), comb=0.125, noise=0.030),
    "celli":    dict(players=6, at=0.45, wide=0.30, tune=5.0, late=0.045, vib=(4.8, 13), slope=(1.95, 1.35), comb=0.120, noise=0.030),
    "basses":   dict(players=4, at=0.35, wide=0.25, tune=4.0, late=0.050, vib=(4.2, 6), slope=(1.80, 1.20), comb=0.110, noise=0.020),
    "solo":     dict(players=1, at=-0.18, wide=0.0, tune=0.0, late=0.0, vib=(5.7, 18), slope=(1.85, 1.30), comb=0.120, noise=0.040),
    "cello":    dict(players=1, at=0.22, wide=0.0, tune=0.0, late=0.0, vib=(5.1, 16), slope=(1.85, 1.30), comb=0.120, noise=0.040),
    "horns":    dict(players=3, at=0.10, wide=0.30, tune=3.0, late=0.025, vib=(4.6, 3), slope=(2.9, 1.55), comb=0.0, noise=0.006),
    "brass":    dict(players=4, at=0.30, wide=0.35, tune=3.0, late=0.020, vib=(4.6, 2), slope=(2.2, 0.95), comb=0.0, noise=0.006),
    "choir":    dict(players=12, at=0.0, wide=0.80, tune=10.0, late=0.110, vib=(4.9, 20), slope=(1.75, 1.45), comb=0.0, noise=0.035),
    "stars":    dict(players=5, at=0.0, wide=0.95, tune=5.0, late=0.250, vib=(3.6, 7), slope=(3.6, 3.0), comb=0.0, noise=0.0),
    "sub":      dict(players=1, at=0.0, wide=0.0, tune=0.0, late=0.0, vib=(0.3, 2), slope=(3.4, 2.6), comb=0.0, noise=0.0),
}
_cycles = {}


def _cycles_for(kind: str, note: float):
    key = (kind, round(note))
    if key not in _cycles:
        v = VOICES[kind]
        top = int(min(11500 / hz(note), 80))
        k = np.arange(1, max(top, 1) + 1)
        comb = np.maximum(np.abs(np.sin(np.pi * k * v["comb"])) / np.sin(np.pi * v["comb"]), 0.12) if v["comb"] else 1.0
        _cycles[key] = [cycle(comb / k ** s) for s in v["slope"]]
    return _cycles[key]


def held(kind: str, note: float, length: float, force: float, *, attack=0.12, release=0.28, arc=(0.80, 1.0, 0.82),
         slide=None, tremble=0.0, seed=0) -> np.ndarray:
    """One note by a section, two channels, dry. `slide` is the note it is reached from, and
    `tremble` how much of it is tremolo."""
    v = VOICES[kind]
    rng = seeded(kind, round(note, 2), round(length, 3), seed)
    t = clock(length + release + v["late"] * 2 + 0.02)
    n = t.size
    soft, strong = _cycles_for(kind, note)
    out = np.zeros((2, n))
    for p in range(v["players"]):
        late = abs(rng.normal(0, v["late"])) if v["players"] > 1 else 0.0
        here = np.maximum(t - late, 0)
        rate = v["vib"][0] * rng.uniform(0.92, 1.08)
        depth = v["vib"][1] * rng.uniform(0.7, 1.25) * (1 - np.exp(-np.maximum(here - 0.13, 0) / 0.32))
        cents = rng.normal(0, v["tune"]) + depth * np.sin(TAU * (rate * here + rng.random()) + 0.6 * wander(n, 0.6, rng)) + 2.2 * wander(n, 0.35, rng)
        if slide is not None:
            cents += (slide - note) * 100 * np.exp(-here / 0.035)
        turns = np.cumsum(hz(note) * 2 ** (cents / 1200)) / RATE + rng.random()
        loud = envelope(here, length, attack, release, arc) * (1 + 0.07 * wander(n, 0.22, rng))
        if tremble:   # each bow goes back and forth in its own time
            strokes = np.cumsum(rng.uniform(11.0, 13.5) * (1 + 0.08 * wander(n, 0.3, rng))) / RATE
            loud *= 1 - tremble * (0.5 + 0.5 * np.cos(TAU * (strokes + rng.random()))) ** 1.5
        bright = np.clip(force * loud * 1.15, 0, 1)
        tone = read(soft, turns) * (1 - bright) + read(strong, turns) * bright
        if v["noise"]:
            hiss = rng.standard_normal(n)
            hiss[1:] -= 0.85 * hiss[:-1]
            tone += v["noise"] * hiss * (1 + 2.5 * np.exp(-here / 0.05))
        side = np.clip(v["at"] + v["wide"] * (2 * (p + 0.5) / v["players"] - 1), -1, 1)
        angle = (side + 1) * np.pi / 4
        tone *= loud
        out[0] += tone * np.cos(angle)
        out[1] += tone * np.sin(angle)
    return out * force / np.sqrt(v["players"])


def reed(note: float, length: float, force: float, seed=0) -> np.ndarray:
    """The game's reed: a hollow, breathing voice between a flute and a fiddle."""
    rng = seeded("reed", note, length, seed)
    f = hz(note)
    t = clock(length + 0.9)
    breath = wander(t.size, 0.11, rng) * 0.8
    vibrato = 0.0032 * np.sin(TAU * 4.65 * t) * (1 - np.exp(-2 * t))
    phase = np.cumsum(TAU * f / RATE * (1 + vibrato - 0.022 * np.exp(-t * 24) + 0.0012 * breath))
    tone = np.sin(phase) + 0.105 * np.sin(2 * phase) + 0.14 * np.sin(3 * phase) + 0.03 * np.sin(4 * phase)
    air = rng.standard_normal(t.size)
    air = np.convolve(air, np.hanning(24) / 12, "same")
    tone += 0.06 * air
    loud = (1 - np.exp(-t * 6.0)) * np.exp(-0.20 * t) * (0.5 + 0.5 * np.cos(np.pi * np.clip((t - length) / 0.85, 0, 1))) * (1 + 0.055 * breath)
    return _place(tone * loud * force, 0.12)


# --- Struck and plucked ------------------------------------------------------------------

def _place(mono: np.ndarray, side: float) -> np.ndarray:
    angle = (np.clip(side, -1, 1) + 1) * np.pi / 4
    return np.stack([mono * np.cos(angle), mono * np.sin(angle)]) * 1.2


def gut(note: float, force: float, seed=0) -> np.ndarray:
    """The game's plucked gut: two strings, a little apart. Struck harder, it speaks brighter."""
    rng = seeded("gut", note, seed)
    f = hz(note)
    slow = (f / 293.66) ** 0.45
    t = clock(min(5.5 / slow, 7.0))
    tone = np.zeros_like(t)
    for detune in (0.999, 1.001):
        for k in range(1, 15):
            partial = f * k * np.sqrt(1 + 0.00023 * k * k) * detune
            if partial > 14000:
                break
            size = np.sin(k * 0.73) / k ** (1.45 - 0.35 * force)
            tone += size * np.sin(TAU * partial * t + rng.uniform(0, 0.4)) * np.exp(-t * (1.15 + 0.55 * k) * slow)
    tick = rng.standard_normal(t.size) * np.exp(-t * 95)
    tone += np.convolve(tick, np.hanning(9) / 4, "same") * 0.10
    return _place(tone * (1 - np.exp(-t * 420)) * force, np.clip((note - 62) / 34, -0.6, 0.6) + rng.uniform(-0.06, 0.06))


def pizz(kind: str, note: float, force: float, seed=0) -> np.ndarray:
    """A section plucking together: short, round, not quite at once."""
    v = VOICES[kind]
    rng = seeded("pizz", kind, note, seed)
    f = hz(note)
    t = clock(1.6)
    out = np.zeros((2, t.size))
    for p in range(v["players"]):
        here = np.maximum(t - abs(rng.normal(0, 0.009)), 0)
        g = f * 2 ** (rng.normal(0, 4) / 1200)
        tone = np.zeros_like(t)
        for k in range(1, 12):
            if g * k > 9000:
                break
            tone += np.sin(np.pi * k * 0.21) / k ** 1.1 * np.sin(TAU * g * k * here) * np.exp(-here * (3.2 + 1.7 * k) * (f / 200) ** 0.35)
        side = np.clip(v["at"] + v["wide"] * (2 * (p + 0.5) / v["players"] - 1), -1, 1)
        out += _place(tone * (1 - np.exp(-here * 600)) * (here > 0), side)
    return out * force * 1.5 / np.sqrt(v["players"])


def clay(note: float, force: float, seed=0) -> np.ndarray:
    """The game's clay bell."""
    rng = seeded("clay", note, seed)
    f = hz(note)
    t = clock(4.2)
    bell = np.zeros_like(t)
    for ratio, gain, decay in [(1, 1, 1.55), (2.014, .38, 2), (2.82, .17, 3), (4.12, .09, 6), (6.1, .03, 9)]:
        if f * ratio < 15000:
            bell += gain * np.sin(TAU * f * ratio * t) * np.exp(-decay * t)
    return _place(bell * (1 - np.exp(-t * 160)) * force, rng.uniform(-0.65, 0.65))


def skin(force: float, pitch=88.0, seed=0) -> np.ndarray:
    """A frame drum, struck with the hand."""
    rng = seeded("skin", force, pitch, seed)
    t = clock(1.5)
    bend = np.cumsum(1 + 0.22 * np.exp(-t * 22)) / RATE
    tone = np.zeros_like(t)
    for ratio, gain, decay in [(1, 1, 4.2), (1.593, .5, 6.5), (2.136, .32, 8), (2.653, .18, 11), (3.6, .10, 15)]:
        tone += gain * np.sin(TAU * pitch * ratio * bend + rng.uniform(0, 1)) * np.exp(-decay * t)
    slap = np.convolve(rng.standard_normal(t.size), np.hanning(14) / 5, "same") * np.exp(-t * 60)
    return _place((tone + slap * (0.25 + 0.6 * force)) * (1 - np.exp(-t * 900)) * force, rng.uniform(-0.12, 0.12) - 0.1)


def great(force: float, pitch=48.0, seed=0) -> np.ndarray:
    """A great drum, across the hall."""
    rng = seeded("great", force, pitch, seed)
    t = clock(3.6)
    bend = np.cumsum(1 + 0.75 * np.exp(-t * 17)) / RATE
    tone = 1.3 * np.sin(TAU * pitch * bend) * np.exp(-t * 1.9) + 0.45 * np.sin(TAU * pitch * 1.52 * bend) * np.exp(-t * 3.4) + 0.2 * np.sin(TAU * pitch * 2.31 * bend) * np.exp(-t * 6)
    thud = np.convolve(rng.standard_normal(t.size), np.hanning(60) / 14, "same") * np.exp(-t * 26)
    return _place((tone + thud * (0.4 + 0.7 * force)) * (1 - np.exp(-t * 500)) * force, 0.05)


def seeds(force: float, seed=0) -> np.ndarray:
    """A gourd with seeds in it."""
    rng = seeded("seeds", force, seed)
    t = clock(0.22)
    hiss = rng.standard_normal(t.size)
    hiss = np.diff(hiss, prepend=0.0)
    return _place(hiss * (1 - np.exp(-t * 90)) * np.exp(-t * 34) * force * 0.5, 0.4 + rng.uniform(-0.1, 0.1))


def surge(length: float, force: float, seed=0) -> np.ndarray:
    """Wind through bronze: a wash that rises to its end and dies there."""
    rng = seeded("surge", length, seed)
    t = clock(length + 2.5)
    x = np.clip(t / length, 0, 1)
    loud = x ** 3 * np.where(t > length, np.exp(-(t - length) * 1.8), 1)
    out = []
    for _ in range(2):
        hiss = rng.standard_normal(t.size)
        out.append(np.convolve(np.diff(hiss, prepend=0.0), np.hanning(9) / 4, "same") * 0.7 * loud * force)
    return np.stack(out)


# --- Wood and air ------------------------------------------------------------------------

def _response(gain) -> np.ndarray:
    """The echo of a filter given as gain against frequency, with the least delay one of its shape
    can have, so that nothing rings before the note."""
    n = 1 << 15
    size = np.maximum(gain(np.fft.rfftfreq(n, 1 / RATE)), 1e-4)
    c = np.fft.irfft(np.log(size), n)
    c[1:n // 2] *= 2
    c[n // 2 + 1:] = 0
    return np.fft.irfft(np.exp(np.fft.rfft(c)), n)[:n // 2]


def _bell(f, at, wide, gain):
    return 1 + (gain - 1) * np.exp(-0.5 * (np.log2(np.maximum(f, 1) / at) / wide) ** 2)


def _wood(low, peaks, rough, seed, top):
    """The body of a bowed instrument: silent below its lowest air, a few great resonances, many
    small ones, and a fall above."""
    rng = np.random.default_rng(seed)
    steps = np.arange(0.9, 5.2, 0.13)
    small = [(low * 2 ** (o + rng.uniform(-0.05, 0.05)), rng.uniform(0.035, 0.07), 10 ** (rng.uniform(-rough, rough) / 20)) for o in steps]

    def gain(f):
        g = 1 / np.sqrt(1 + (low / np.maximum(f, 1)) ** 6)
        for at, wide, size in peaks + small:
            g = g * _bell(f, at, wide, size)
        return g / np.sqrt(1 + (f / top) ** 5)
    return gain


def _mouth(peaks, top):
    def gain(f):
        g = 0.05 + sum(a * np.exp(-0.5 * ((f - at) / w) ** 2) for at, w, a in peaks)
        return g / np.sqrt(1 + (90 / np.maximum(f, 1)) ** 6) / np.sqrt(1 + (f / top) ** 4)
    return gain


BODY = {
    "violins": _wood(205, [(285, .16, 1.7), (460, .13, 1.7), (560, .12, 1.6), (1150, .3, .85), (2500, .42, 1.15)], 4.0, 1, 4600),
    "seconds": _wood(200, [(280, .16, 1.7), (450, .13, 1.6), (540, .12, 1.5), (1100, .3, .9), (2300, .42, 1.15)], 4.0, 2, 4300),
    "solo": _wood(205, [(275, .14, 1.8), (440, .11, 1.8), (545, .11, 1.8), (1200, .3, .85), (2650, .4, 1.25)], 5.0, 3, 4800),
    "violas": _wood(140, [(220, .16, 1.7), (350, .14, 1.6), (430, .12, 1.5), (1000, .35, 1.0), (1900, .4, 1.1)], 4.0, 4, 3900),
    "celli": _wood(68, [(104, .18, 1.6), (185, .14, 1.6), (230, .12, 1.4), (600, .4, 1.1), (1500, .4, 1.1)], 4.0, 5, 3400),
    "cello": _wood(68, [(100, .16, 1.7), (175, .12, 1.7), (220, .11, 1.6), (620, .35, 1.15), (1700, .4, 1.25)], 5.0, 6, 3900),
    "basses": _wood(40, [(62, .2, 1.4), (110, .16, 1.4), (300, .4, 1.1)], 3.0, 7, 1900),
    "horns": _mouth([(340, 210, 1.0), (750, 330, .45), (1500, 600, .12)], 2600),
    "brass": _mouth([(260, 220, 1.0), (700, 420, .60), (1700, 900, .28)], 3800),
    "choir": _mouth([(380, 130, 1.0), (780, 170, .55), (1150, 200, .16), (2650, 380, .10), (3500, 500, .05)], 5000),
}
# What is sent to the hall, against what is heard near.
FAR = {"violins": .50, "seconds": .54, "violas": .52, "celli": .45, "basses": .38, "solo": .48, "cello": .46, "horns": .85, "brass": .70, "choir": 1.0,
       "stars": 1.3, "sub": .08, "reed": .55, "gut": .36, "pizz": .42, "clay": .60, "skin": .32, "great": .60, "seeds": .35, "surge": .5}
_hall = None


def hall() -> np.ndarray:
    """A high stone room: a few first echoes, then a tail in which the bright sounds die first."""
    global _hall
    if _hall is None:
        rng = np.random.default_rng(1723)
        t = clock(4.2)
        sides = []
        for side in range(2):
            tail = np.zeros_like(t)
            white = np.fft.rfft(rng.standard_normal(t.size))
            f = np.fft.rfftfreq(t.size, 1 / RATE)
            for at, last in [(90, 3.3), (220, 3.5), (520, 3.1), (1200, 2.5), (2700, 1.75), (5600, 1.05)]:
                part = np.fft.irfft(white * np.exp(-0.5 * (np.log2(np.maximum(f, 1) / at) / 0.62) ** 2) * (at / 520) ** -0.62, t.size)
                tail += part * np.exp(-6.9 * t / last)
            tail *= (1 - np.exp(-np.maximum(t - 0.022, 0) / 0.030))
            tail /= np.sqrt(np.sum(tail ** 2))
            for _ in range(16):
                at = int(RATE * rng.uniform(0.014, 0.085))
                tail[at] += rng.choice([-1, 1]) * 0.16 * np.exp(-at / RATE * 14)
            sides.append(tail)
        _hall = np.stack(sides)
    return _hall


_rooms = {}


def _room(kind: str) -> np.ndarray:
    """What becomes of one click from an instrument: its body, then the hall."""
    if kind not in _rooms:
        ir = hall() * FAR[kind]
        ir[:, 0] += 1.0
        if kind in BODY:
            body = _response(BODY[kind])
            n = 1 << int(np.ceil(np.log2(ir.shape[1] + body.size)))
            ir = np.fft.irfft(np.fft.rfft(ir, n) * np.fft.rfft(body, n), n)[:, :ir.shape[1]]
        _rooms[kind] = ir
    return _rooms[kind]


CALLS = {"reed": reed, "gut": gut, "pizz": pizz, "clay": clay, "skin": skin, "great": great, "seeds": seeds, "surge": surge}


def bus(kind: str, notes: list) -> tuple[int, np.ndarray]:
    """Some notes of one instrument, through its body and the hall: the sample they begin at, and
    their sound to the end of its echo. A note is (start, call, arguments, named arguments)."""
    sounds = [(round(RATE * start), held(kind, *args, **named) if call == "held" else CALLS[call](*args, **named)) for start, call, args, named in notes]
    first = min(a for a, _ in sounds)
    dry = np.zeros((2, max(a + x.shape[1] for a, x in sounds) - first))
    for a, x in sounds:
        dry[:, a - first:a - first + x.shape[1]] += x
    ir = _room(kind)
    size = dry.shape[1] + ir.shape[1]
    n = 1 << int(np.ceil(np.log2(size)))
    return first, np.fft.irfft(np.fft.rfft(dry, n) * np.fft.rfft(ir, n), n)[:, :size]


def loudness(stereo: np.ndarray) -> float:
    """How loud it is heard, in LUFS (ITU-R BS.1770: weighted, and leaving out the silences)."""
    n = 1 << int(np.ceil(np.log2(stereo.shape[1])))
    f = np.fft.rfftfreq(n, 1 / RATE)
    weight = (1 / np.sqrt(1 + (38 / np.maximum(f, 0.1)) ** 4)) * np.sqrt((1 + (10 ** (4 / 20) * f / 1500) ** 2) / (1 + (f / 1500) ** 2))
    x = np.fft.irfft(np.fft.rfft(stereo, n) * weight, n)[:, :stereo.shape[1]]
    step = RATE // 10
    n = x.shape[1] // step
    power = (x[:, :n * step] ** 2).reshape(2, n, step).mean(2).sum(0)
    block = np.convolve(power, np.ones(4) / 4, "valid")
    keep = block[block > 10 ** ((-70 + 0.691) / 10)]
    if not keep.size:
        return -99.0
    keep = keep[keep > keep.mean() * 0.1]
    return float(-0.691 + 10 * np.log10(keep.mean()))

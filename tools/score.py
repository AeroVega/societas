"""Societas' score: what the orchestra (tools/orchestra.py) plays, and rendering it.

    py -3.12 tools/score.py [piece ...] [--mix folder]

Writes game/assets/audio/score/*.ogg through Blender's Ogg writer (set BLENDER, or have Blender
where Steam or its installer puts it). With --mix it also leaves each piece whole, as .wav, in
that folder, to be listened to.

Everything grows from the first fire's three notes, D A D, and the four plucked lines the game
has always played (soundscape.gd). A piece of the game's score is three stems that play
together, so that the world can thin or fill them (soundscape.gd):

    ground   basses, low strings, horns, choir: what the rest stands on
    hands    plucked gut, pizzicato, drums, seeds: what moves
    voice    violins, a solo fiddle, the reed, bells: what sings

The film's music is one piece cut where its pictures are (formation_film.gd): each part starts
with its own cue and rings on over the next, so a slow frame can never pull them apart. So is
the music of the ages (scripts/life): one piece for each chapter, begun as its low flight begins,
and two for the flights round the planet between them, which last as long as they are needed.
"""
import json
import os
import subprocess
import sys
import tempfile
import wave
from concurrent.futures import ProcessPoolExecutor
from itertools import product
from pathlib import Path

import numpy as np

import orchestra as o

OUT = Path(__file__).resolve().parents[1] / "game/assets/audio/score"
STEMS = ["ground", "hands", "voice"]
LOUD = {"mark": -17.5, "film": -17.0, "ages": -18.0, "answers": -18.0}   # LUFS of a whole piece, all its stems together
ELSE_LOUD = -15.5
# The balance: how loud each instrument is at full force.
MIX = {"violins": .40, "seconds": .15, "violas": .13, "celli": .125, "basses": .25, "solo": .36, "cello": .22, "horns": .15, "brass": .20, "choir": .15,
       "stars": .05, "sub": .32, "reed": .30, "gut": .48, "pizz": .42, "clay": .20, "skin": .62, "great": .42, "seeds": 1.8, "surge": 1.6}

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
SHAPES = {"": (0, 4, 7), "m": (0, 3, 7), "5": (0, 7), "add9": (0, 2, 4, 7), "m7": (0, 3, 7, 10), "maj7": (0, 4, 7, 11), "m9": (0, 2, 3, 7, 10),
          "sus4": (0, 5, 7), "sus2": (0, 2, 7), "7sus4": (0, 5, 7, 10), "madd9": (0, 2, 3, 7), "6": (0, 4, 7, 9)}


def pitch(name: str) -> int:
    n = NAMES[name[0]]
    for c in name[1:]:
        if c in "#b":
            n += 1 if c == "#" else -1
    return n + 12 * (int(name[-1]) + 1)


def chord(name: str):
    """(bass, notes) as pitch classes: "Bm7", "D/F#", "Gmaj7"."""
    top, _, low = name.partition("/")
    k = 2 if len(top) > 1 and top[1] in "#b" else 1
    root = pitch(top[:k] + "0") % 12
    return (pitch(low + "0") % 12 if low else root), [(root + s) % 12 for s in SHAPES[top[k:]]]


def tune(text: str):
    """"D4:1 A4:1.5 -:.5" as (note or None, start, beats)."""
    at, out = 0.0, []
    for word in text.split():
        name, beats = word.split(":")
        out.append((None if name == "-" else pitch(name), at, float(beats)))
        at += float(beats)
    return out


class Piece:
    def __init__(self, name: str, beat: float, chords: str = "", bar: float = 4, tail: float = 5.0):
        self.name, self.beat, self.bar, self.tail = name, beat, bar, tail
        self.chords = chords.split()
        self.length = len(self.chords) * bar * beat
        self.notes = {}
        self.rng = np.random.default_rng(o.zlib.crc32(name.encode()))
        self._voices = None

    def add(self, stem, kind, at, call, *args, **named):
        self.notes.setdefault((stem, kind), []).append((max(float(at), 0.0), call, args, named))

    def near(self, by=0.010):
        """How far from the beat a hand lands."""
        return float(np.clip(self.rng.normal(0, by), -2 * by, 2 * by))

    def take(self, other, at):
        """Another piece's notes, from `at` seconds on, all in one stem: a part at its own pace."""
        for (_stem, kind), notes in other.notes.items():
            for when, call, args, named in notes:
                self.add("all", kind, when + at, call, *args, **named)

    # --- Layers, over the piece's chords. `bars` is a range, `force` a number or (from, to) ---

    def _force(self, force, bars, i):
        if isinstance(force, tuple):
            return force[0] + (force[1] - force[0]) * (i - bars.start) / max(len(bars) - 1, 1)
        return force

    def voices(self):
        """Every chord in four parts, each part moving as little as it can."""
        if self._voices is None:
            spans = [(48, 60), (55, 66), (60, 71), (64, 76)]
            before, out = (50, 57, 62, 66), []
            for name in self.chords:
                bass, tones = chord(name)
                choices = [[n for n in range(a, b + 1) if n % 12 in tones] for a, b in spans]
                best = None
                for v in product(*choices):
                    if any(b - a < 2 for a, b in zip(v, v[1:])):
                        continue
                    cost = sum(abs(a - b) for a, b in zip(v, before)) + 0.05 * sum((a - m) ** 2 for a, m in zip(v, (53, 60, 65, 70)))
                    cost += 7 * len(set(tones[1:] if len(tones) > 3 else tones) - {n % 12 for n in v})
                    # Two parts in step on a bare fifth or octave sound like one.
                    cost += sum(3 for i in range(4) for j in range(i) if (v[i] - v[j]) % 12 in (0, 7) and (before[i] - before[j]) % 12 == (v[i] - v[j]) % 12 and v[i] != before[i])
                    if best is None or cost < best[0]:
                        best = (cost, v)
                before = best[1]
                out.append(before)
            self._voices = out
        return self._voices

    def pad(self, bars, force, parts=("celli", "violas", "violas", "seconds"), stem="ground", up=0, **named):
        """The chords, held. A part that keeps its note keeps its bow on it."""
        voices = self.voices()
        for part, kind in enumerate(parts):
            if not kind:
                continue
            i = bars.start
            while i < bars.stop:
                j = i + 1
                while j < bars.stop and voices[j][part] == voices[i][part] and j - i < 3:
                    j += 1
                length = (j - i) * self.bar * self.beat
                self.add(stem, kind, i * self.bar * self.beat + abs(self.near(.02)), "held", voices[i][part] + up, length, self._force(force, bars, i),
                         **{**dict(attack=.55, release=.75, arc=(.72, 1.0, .74), seed=i), **named})
                i = j

    def bass(self, bars, force, kinds=("basses",), low=33, stem="ground", every=None, **named):
        for i in bars:
            root = chord(self.chords[i])[0]
            n = low + (root - low) % 12
            steps = [0.0] if every is None else np.arange(0, self.bar, every)
            for s in steps:
                for kind in kinds:
                    up = 12 if kind in ("celli", "cello") else 0
                    length = (self.bar if every is None else every) * self.beat
                    self.add(stem, kind, (i * self.bar + s) * self.beat, "held", n + up, length * (1 if every is None else .8), self._force(force, bars, i),
                             **{**dict(attack=.22 if every is None else .05, release=.5 if every is None else .2, arc=(.85, 1.0, .8), seed=i), **named})

    def arpeggio(self, bars, force, figure, step=.5, low=50, kind="gut", stem="hands", skip=0.0):
        """`figure` climbs the chord's notes from `low`: 0 is the lowest root, 1 the next note..."""
        for i in bars:
            bass, tones = chord(self.chords[i])
            start = low + (bass - low) % 12
            ladder = [n for n in range(start, start + 40) if n % 12 in tones or n == start]
            for s in range(int(round(self.bar / step))):
                k = figure[(s + (i - bars.start) * int(round(self.bar / step))) % len(figure)]
                if k is None or (s and self.rng.random() < skip):
                    continue
                f = self._force(force, bars, i) * (1.0 if s == 0 else .80 if s % 2 == 0 else .66) * self.rng.uniform(.9, 1.08)
                at = (i * self.bar + s * step) * self.beat + self.near()
                if kind == "gut":
                    self.add(stem, "gut", at, "gut", ladder[k], f, seed=s % 5)
                else:
                    self.add(stem, "pizz", at, "pizz", kind, ladder[k], f, seed=s % 5)

    def drive(self, bars, force, figure, step=.5, low=38, kind="celli", stem="ground"):
        """`arpeggio` with short bows: strings that will not stand still."""
        for i in bars:
            bass, tones = chord(self.chords[i])
            start = low + (bass - low) % 12
            ladder = [n for n in range(start, start + 40) if n % 12 in tones or n == start]
            for s in range(int(round(self.bar / step))):
                k = figure[(s + (i - bars.start) * int(round(self.bar / step))) % len(figure)]
                if k is None:
                    continue
                self.add(stem, kind, (i * self.bar + s * step) * self.beat, "held", ladder[k], step * self.beat * .62,
                         self._force(force, bars, i) * (1.0 if s % 4 == 0 else .74), attack=.025, release=.10, arc=(1.0, .8, .5), seed=s % 7)

    def sing(self, text, bar, force, kinds=("violins",), up=0, stem="voice", smooth=True):
        """A melody from the start of a bar. Long notes swell, high ones carry a little more."""
        before = None
        for n, at, beats in tune(text):
            if n is None:
                before = None
                continue
            start = (bar * self.bar + at) * self.beat
            length = beats * self.beat
            f = float(force * (1 + .012 * (n - 74)) * self.rng.uniform(.96, 1.04))
            for kind in kinds:
                if kind == "reed":
                    self.add(stem, "reed", start + self.near(), "reed", n + up, length, f)
                elif kind == "gut":
                    self.add(stem, "gut", start + self.near(), "gut", n + up, f)
                elif kind == "clay":
                    self.add(stem, "clay", start + self.near(), "clay", n + up, f)
                else:
                    slide = before + up if smooth and before is not None and 0 < abs(n - before) <= 9 and beats >= 1 else None
                    lone = kind in ("solo", "cello")
                    self.add(stem, kind, start + (self.near(.012) if lone else 0), "held", n + up, length * (1.0 if smooth else .7), f, attack=.09 if lone else .13,
                             release=.24, arc=(.78, 1.0, .72) if beats >= 1.5 else (.9, 1.0, .85), slide=slide, seed=int(at * 4))
            before = n

    def drums(self, bars, force, pattern, step=.5, kind="skin", stem="hands"):
        """`pattern` as text: X strong, x light, . nothing."""
        for i in bars:
            for s in range(int(round(self.bar / step))):
                c = pattern[(s + (i - bars.start) * int(round(self.bar / step))) % len(pattern)]
                if c == ".":
                    continue
                f = self._force(force, bars, i) * (1.0 if c == "X" else .52) * self.rng.uniform(.9, 1.1)
                at = (i * self.bar + s * step) * self.beat + abs(self.near(.007))
                self.add(stem, kind, at, kind, round(float(f), 3), seed=s % 4)


# --- The opening ---------------------------------------------------------------------------

def the_field():
    """Under the title and New Game: the young system. The fire's call becomes a long melody."""
    p = Piece("field", .80, "Dadd9 Dadd9 G/D D Bm7 Gmaj7 Em9 A7sus4  D/F# G Bm7 A G D/F# Em7 Asus4"
              " Bm G D A/C# Em7 Bm/D Cmaj7 A  Dadd9 C/D G/D D Gmaj7 Em7 Asus4 A7sus4", tail=6)
    p.pad(range(0, 8), (.34, .44), ("celli", "violas", "violas", None))
    p.pad(range(8, 16), (.46, .56))
    p.pad(range(16, 24), (.60, .66))
    p.pad(range(24, 32), (.44, .32), ("celli", "violas", "violas", "choir"))
    p.pad(range(4, 24), (.16, .42), (None, None, "choir", "choir"), up=0, attack=1.2, release=1.4)
    p.bass(range(0, 8), .36, ("basses", "sub"))
    p.bass(range(8, 24), (.44, .58), ("basses", "celli", "sub"))
    p.bass(range(24, 32), (.42, .32), ("basses", "sub"))
    rise = [0, 2, 3, 5, 4, 3, 2, 1]
    p.arpeggio(range(0, 8), (.34, .46), rise, skip=.12)
    p.arpeggio(range(8, 16), (.46, .54), [0, 2, 3, 4, 5, 6, 4, 3])
    p.arpeggio(range(16, 24), (.52, .58), [0, 3, 2, 4, 3, 5, 4, 6, 5, 4, 6, 5, 4, 3, 2, 1], step=.5)
    p.arpeggio(range(16, 24), (.24, .32), [None, 4, None, 6, None, 5, None, 7], low=62)
    p.arpeggio(range(24, 32), (.46, .30), rise, skip=.15)
    p.arpeggio(range(12, 24), (.30, .46), [0, None, None, None, 2, None, 1, None], low=38, kind="celli")
    p.drums(range(8, 16), (.20, .30), "X...x...X..xx...")
    p.drums(range(16, 24), (.34, .42), "X..x..x.X..x.xx.")
    p.drums(range(16, 24), (.16, .26), "X.......X.......", kind="great")
    p.drums(range(16, 24), .30, ".xXx.xXx", kind="seeds")
    p.sing("D4:1 A4:1 D5:2  E5:1 A5:1.5 G5:.5 F#5:1  G5:1 D5:2 B4:1  A4:3 -:1  D5:1 F#5:1 A5:2  G5:1.5 F#5:.5 D5:2  E5:1 F#5:.5 G5:.5 B4:2  D5:2 E5:2", 0, .50, ("solo", "reed"))
    p.sing("A4:1 D5:1 F#5:2  G5:1 B5:1.5 A5:.5 G5:1  F#5:1 D5:1 A5:2  E5:3 C#5:1  D5:1 G5:1 B5:2  A5:1.5 G5:.5 F#5:2  G5:1 F#5:.5 E5:.5 D5:1 B4:1  D5:2 E5:2", 8, .56)
    p.sing("F#3:2 A3:2  B3:3 D4:1  D4:2 F#4:2  E4:2 C#4:2  B3:2 D4:2  D4:2 A3:2  G3:2 B3:2  A3:4", 8, .46, ("cello",), stem="ground")
    high = "F#5:1 B5:1 D6:2  B5:1.5 A5:.5 G5:2  A5:1 F#5:1 D5:1 F#5:1  E5:3 E5:1  G5:1 B5:1 E6:2  D6:1.5 C#6:.5 B5:1 F#5:1  G5:2 E5:1 G5:1  A5:2 E5:2"
    p.sing(high, 16, .68)
    p.sing(high, 16, .40, ("seconds", "solo"), up=-12)
    p.sing("D4:2 F#4:2  G4:3 D4:1  F#4:2 A4:2  E4:4  G4:2 E4:2  F#4:4  E4:2 G4:2  E4:2 C#4:2", 16, .44, ("horns",), stem="ground")
    p.sing("D5:2 A4:2  G4:2 E4:2  G4:1 B4:1 D5:2  A4:4  B4:2 D5:2  E5:1.5 D5:.5 B4:2  D5:2 E5:2  A4:4", 24, .44, ("reed", "solo"))
    p.sing("-:4 -:2 A5:2  -:4 F#6:4  -:4 B5:2 D6:2  -:4 E6:4", 0, .5, ("clay",))
    p.sing("D6:4 -:4 A6:4 -:4 B6:4 -:4 E6:4 -:4", 24, .45, ("clay",))
    for i, n in [(0, 86), (6, 90), (14, 88), (22, 91), (26, 86)]:
        p.add("voice", "stars", i * 3.2, "held", n, 7.5, .5, attack=2.6, release=3.0, seed=i)
    return [p]


def the_mark():
    """While the emblem puts itself together (scripts/opening/emblem.gd): stones, leaves and
    letters all fall on notes of one chord, which is whole when the mark is, at 5.15 s."""
    p = Piece("mark", 1.0, tail=0)
    p.length, p.tail = 5.15, 8.0
    p.add("all", "sub", 0, "held", 26, 6.6, .55, attack=2.0, release=3.5, arc=(.4, .8, 1.0))
    p.add("all", "basses", 0, "held", 38, 7.0, .55, attack=2.2, release=3.0, arc=(.3, .8, 1.0))
    for i, (n, kind) in enumerate([(50, "celli"), (57, "violas"), (62, "violas"), (66, "seconds"), (69, "violins"), (74, "violins"), (78, "violins"), (81, "violins")]):
        at = .5 + .56 * i
        p.add("all", kind, at, "held", n, 7.6 - at, .30 + .035 * i, attack=1.1, release=3.2, arc=(.45, .8 + .02 * i, 1.0), tremble=.35 if i > 4 else 0, seed=i)
    for i, n in enumerate([62, 69, 74]):
        p.add("all", "choir", 2.2 + .5 * i, "held", n, 5.2 - .5 * i, .42, attack=1.8, release=3.4, arc=(.3, .8, 1.0))
    # The stones, ever quicker, climbing with the walls.
    ladder = [n for n in range(50, 92) if n % 12 in (2, 4, 6, 9, 11)]
    at, k = .85, 0
    while at < 4.85:
        x = (at - .85) / 4.0
        n = ladder[int(np.clip(x * 15 + p.rng.integers(-1, 4), 0, len(ladder) - 1))]
        p.add("all", "gut", at, "gut", n, round(float(.22 + .26 * x + p.rng.uniform(-.04, .04)), 3), seed=k)
        at += (.30 - .19 * x) * p.rng.uniform(.8, 1.2)
        k += 1
    # The name, letter by letter.
    for i, n in enumerate([74, 76, 78, 81, 83, 86, 88, 90]):
        p.add("all", "clay", 2.3 + .22 * i + .62, "clay", n, .55 + .05 * i, seed=i)
    p.add("all", "surge", 2.6, "surge", 2.55, .55)
    p.add("all", "great", 5.13, "great", .50)
    p.add("all", "gut", 5.15, "gut", 50, .75)
    p.add("all", "gut", 5.16, "gut", 57, .60)
    p.add("all", "gut", 5.18, "gut", 62, .60)
    p.add("all", "horns", 5.0, "held", 62, 1.6, .55, attack=.15, release=2.2, arc=(1.0, .7, .3))
    p.add("all", "horns", 5.0, "held", 57, 1.6, .50, attack=.15, release=2.2, arc=(1.0, .7, .3))
    return [p]


def the_formation():
    """The film, to its pictures: blows at 10.0, 15.6 and 22.6 s, the crust clearing from 27.6,
    the hand-over at 38.5. Each part's clock starts at its own cue."""
    def part(name, start, end, tail):
        p = Piece("film_" + name, 1.0, tail=0)
        p.length, p.tail = end - start, tail
        p.start = start
        return p
    gather = part("gather", 0, 10.0, 3.5)
    first = part("first", 10.0, 17.8, 5.0)
    fall = part("fall", 17.8, 22.6, 1.2)
    giant = part("giant", 22.6, 27.6, 4.0)
    reveal = part("reveal", 27.6, 38.48, 4.5)
    home = part("home", 38.48, 52.0, 3.0)
    rng = np.random.default_rng(38)

    def add(p, kind, at, call, *args, **named):
        p.add("all", kind, at - p.start, call, *args, **named)

    def figure(p, start, end, notes, step, force, kind="celli"):
        """A short bowed figure, over and over."""
        n = int(round((end - start) / step))
        for i in range(n):
            x = i / max(n - 1, 1)
            add(p, kind, start + i * step, "held", notes[i % len(notes)], step * .62, (force[0] + (force[1] - force[0]) * x) * (1.0 if i % 4 == 0 else .74),
                attack=.025, release=.10, arc=(1.0, .8, .5), seed=i % 7)

    # Dust: a floor of low strings, and grains that begin to find each other.
    p = gather
    add(p, "sub", 0, "held", 26, 10.0, .70, attack=3.0, release=1.2, arc=(.4, .7, 1.0))
    add(p, "basses", 0, "held", 38, 10.0, .62, attack=3.0, release=1.0, arc=(.35, .65, 1.0))
    add(p, "celli", 1.0, "held", 45, 9.0, .44, attack=3.0, release=.8, arc=(.35, .65, 1.0))
    add(p, "choir", 3.0, "held", 62, 7.0, .40, attack=3.0, release=1.2, arc=(.3, .6, 1.0))
    add(p, "choir", 4.6, "held", 65, 5.4, .40, attack=2.6, release=1.2, arc=(.3, .6, 1.0))
    grains = [50, 53, 55, 57, 60, 62, 65, 67, 69, 72, 74, 77, 79, 81]
    at, k = .9, 0
    while at < 9.85:
        x = at / 10
        add(p, "gut", at, "gut", grains[int(np.clip(rng.normal(4 + 5 * x, 2.6), 0, 13))], round(float(.26 + .34 * x * rng.uniform(.7, 1.1)), 3), seed=k)
        at += (.85 - .70 * x) * rng.uniform(.6, 1.35)
        k += 1
    figure(p, 4.4, 10.0, [38, 38, 45, 38, 41, 38, 45, 48], .20, (.16, .62))
    figure(p, 7.2, 10.0, [50, 50, 57, 50, 53, 50, 57, 60], .20, (.14, .50), "violas")
    for at, n, f in [(5.2, 69, .26), (6.4, 74, .32), (7.6, 77, .38), (8.8, 81, .48)]:
        add(p, "violins", at, "held", n, 10.0 - at, f, attack=.9, release=.25, arc=(.45, .75, 1.0), tremble=.8, seed=int(at * 10))
    for at, f in [(3.0, .22), (5.0, .30), (6.6, .34), (7.8, .42), (8.6, .46), (9.2, .52), (9.6, .58), (9.8, .64)]:
        add(p, "great", at, "great", f, seed=int(at * 5))
    add(p, "surge", 6.6, "surge", 3.4, .7)

    # The first blow, and the race that follows it to the second.
    p = first
    for n in (26, 38, 45, 50):
        add(p, "brass" if n > 30 else "sub", 10.0, "held", n, 1.3, .80, attack=.03, release=1.6, arc=(1.0, .6, .25))
    for n, kind in [(62, "violas"), (65, "seconds"), (69, "violins"), (74, "violins")]:
        add(p, kind, 10.0, "held", n, .8, .70, attack=.02, release=1.4, arc=(1.0, .5, .2))
    add(p, "great", 10.0, "great", .95)
    figure(p, 11.0, 15.6, [38, 45, 50, 45, 41, 45, 50, 45], .1917, (.30, .66))
    figure(p, 12.92, 15.6, [58, 62, 65, 62, 60, 64, 67, 64], .1917, (.30, .56), "violas")
    for at, end, notes in [(11.0, 12.92, (38, 57, 65)), (12.92, 14.45, (34, 58, 65)), (14.45, 15.6, (36, 60, 67))]:
        add(p, "basses", at, "held", notes[0], end - at, .55, attack=.1, release=.3)
        for n in notes[1:]:
            add(p, "horns", at, "held", n, end - at, .44, attack=.18, release=.4)
    for at, end, n in [(11.4, 12.15, 69), (12.15, 12.92, 74), (12.92, 14.05, 77), (14.05, 14.45, 74), (14.45, 15.02, 79), (15.02, 15.6, 81)]:
        add(p, "violins", at, "held", n, end - at, .60, attack=.08, release=.2)
        add(p, "seconds", at, "held", n - 12, end - at, .50, attack=.08, release=.2)
    for i in range(12):
        add(p, "great", 11.0 + i * .3834, "great", round(.26 + .028 * i, 3), seed=i % 3)
    add(p, "great", 15.6, "great", 1.0)
    for n, kind in [(26, "sub"), (34, "brass"), (46, "brass"), (53, "brass"), (58, "horns"), (62, "horns")]:
        add(p, kind, 15.6, "held", n, 1.5, .84, attack=.03, release=2.4, arc=(1.0, .6, .3))
    # The film may stay in what follows until the planet is ready: it only fades.
    add(p, "violins", 16.0, "held", 74, 2.6, .34, attack=1.0, release=3.0, arc=(.4, 1.0, .6), tremble=.6)
    add(p, "violins", 16.3, "held", 69, 2.6, .30, attack=1.0, release=3.0, arc=(.4, 1.0, .6), tremble=.6)
    add(p, "choir", 16.0, "held", 62, 3.0, .36, attack=1.2, release=3.0)
    for i, n in enumerate([74, 70, 65, 62, 58, 53]):
        add(p, "gut", 16.1 + i * .27, "gut", n, .42 - .03 * i, seed=i)

    # What is coming: every voice climbs, over one note that will not move.
    p = fall
    add(p, "sub", 17.8, "held", 33, 4.75, .80, attack=.8, release=.12, arc=(.4, .7, 1.0))
    add(p, "basses", 17.8, "held", 33, 4.75, .74, attack=.6, release=.12, arc=(.4, .7, 1.0))
    climb = [57, 61, 64, 67, 70, 73, 76, 79, 82]
    for i, n in enumerate(climb):
        at = 17.8 + .48 * i
        kind = "celli" if n < 60 else "violas" if n < 66 else "seconds" if n < 72 else "violins"
        add(p, kind, at, "held", n, 22.55 - at, .34 + .045 * i, attack=.35, release=.07, arc=(.55, .8, 1.0), tremble=.85, seed=i)
    figure(p, 17.8, 22.5, [45, 46, 45, 43], .1469, (.24, .80))
    for at, n in [(19.2, 45), (20.4, 52), (21.4, 57)]:
        add(p, "brass", at, "held", n, 22.55 - at, .72, attack=1.0, release=.07, arc=(.25, .6, 1.0))
    at = 17.8
    while at < 22.5:
        x = (at - 17.8) / 4.8
        add(p, "great", at, "great", round(.14 + .62 * x * x, 3), seed=int(at * 7) % 5)
        at += .46 - .36 * x
    add(p, "surge", 18.4, "surge", 4.15, 1.0)

    # The blow, and then almost nothing: a heart, a high light, one fiddle.
    p = giant
    add(p, "great", 22.6, "great", 1.0, pitch=41.0)
    add(p, "great", 22.63, "great", .9, pitch=52.0, seed=2)
    for n, kind in [(26, "sub"), (26, "brass"), (38, "brass"), (45, "brass"), (50, "brass"), (57, "horns"), (62, "horns")]:
        add(p, kind, 22.6, "held", n, 1.8, .95, attack=.02, release=2.6, arc=(1.0, .62, .3))
    for at, f in [(24.3, .30), (24.62, .20), (25.5, .32), (25.82, .22), (26.6, .36), (26.9, .26)]:
        add(p, "great", at, "great", f, pitch=44.0, seed=int(at * 3))
    add(p, "stars", 23.6, "held", 93, 3.4, .55, attack=1.4, release=2.5)
    add(p, "stars", 24.4, "held", 86, 3.2, .60, attack=1.4, release=2.5)
    for at, length, n, f in [(24.4, .8, 62, .42), (25.2, .8, 69, .46), (26.0, 1.1, 74, .52), (27.1, .5, 76, .52)]:
        add(p, "solo", at, "held", n, length, f, attack=.10, release=.35, slide=n - 2 if at > 25 else None)
    for n, at in [(50, 24.8), (57, 25.4), (62, 26.0), (67, 26.5)]:
        add(p, "choir", at, "held", n, 27.7 - at, .46, attack=1.2, release=.9, arc=(.35, .7, 1.0))
        add(p, "celli" if n < 60 else "violas", at, "held", n, 27.7 - at, .38, attack=1.2, release=.7, arc=(.35, .7, 1.0))

    # The planet: sixteen beats of 0.68 s, the fire's call grown to its full height.
    p = reveal
    b = .68
    q = Piece("reveal_chords", b, "Gadd9 D/F# Em9 Bm7 Gmaj7 D/A Asus4 A", bar=2)
    q.rng = rng
    grow = lambda i: .50 + .055 * i
    voices = q.voices()
    for i, name in enumerate(q.chords):
        at = 27.6 + i * 2 * b
        bass, tones = chord(name)
        low = 33 + (bass - 33) % 12
        for kind, n in [("basses", low), ("sub", low - 12 if low > 38 else low), ("celli", low + 12)]:
            add(p, kind, at, "held", n, 2 * b, grow(i), attack=.12, release=.35)
        for part, kind in enumerate(["celli", "violas", "violas", "seconds"]):
            add(p, kind, at, "held", voices[i][part], 2 * b, grow(i) * .92, attack=.22, release=.45, arc=(.8, 1.0, .9), seed=i)
        for part in (1, 2, 3):
            add(p, "choir", at, "held", voices[i][part], 2 * b, .34 + .05 * i, attack=.35, release=.7, seed=i)
        if i >= 2:
            for part in (0, 1):
                add(p, "horns", at, "held", voices[i][part], 2 * b, .30 + .05 * i, attack=.2, release=.4, seed=i)
            add(p, "great", at, "great", round(.24 + .055 * i, 3), seed=i % 3)
        if i >= 4:
            add(p, "great", at + 1.5 * b, "great", round(.14 + .05 * i, 3), seed=i % 3 + 3)
            add(p, "brass", at, "held", low + 12, 2 * b, .26 + .06 * i, attack=.18, release=.35)
        ladder = [n for n in range(low + 12, low + 52) if n % 12 in tones]
        for k in range(8):
            add(p, "gut", at + k * b / 4 + float(rng.uniform(0, .008)), "gut", ladder[min(k + 1, len(ladder) - 1)], round(.34 + .03 * i - .012 * k, 3), seed=k)
    line = "D5:1 G5:1 A5:1.5 G5:.5 F#5:1 B5:1 A5:1 D6:1 B5:1.5 A5:.5 A5:1 F#5:1 A5:1 B5:1 C#6:2"
    for n, at, beats in tune(line):
        f = .56 + .022 * at
        add(p, "violins", 27.6 + at * b, "held", n, beats * b, f, attack=.09, release=.22, seed=int(at * 4))
        add(p, "seconds", 27.6 + at * b, "held", n - 12, beats * b, f * .95, attack=.09, release=.22, seed=int(at * 4))
        add(p, "solo", 27.6 + at * b, "held", n, beats * b, f * .7, attack=.08, release=.2)
        if at >= 8:
            add(p, "horns", 27.6 + at * b, "held", n - 12, beats * b, f * .8, attack=.08, release=.25)
    add(p, "surge", 29.6, "surge", 3.4, .55)
    add(p, "surge", 35.2, "surge", 3.25, .95)

    # Home: the whole chord, letting go one voice at a time, and the call as it always was.
    p = home
    s = 38.48
    add(p, "great", s, "great", .85, pitch=44.0)
    for n, kind, length, f in [(26, "sub", 5.0, .8), (38, "basses", 5.5, .7), (45, "celli", 6.0, .62), (50, "celli", 6.5, .6), (57, "violas", 7.0, .56), (62, "violas", 7.5, .54), (66, "seconds", 7.0, .52),
                               (69, "seconds", 8.0, .5), (74, "violins", 6.0, .6), (86, "violins", 4.5, .56), (50, "horns", 3.6, .6), (57, "horns", 3.6, .6), (62, "choir", 7.0, .5), (69, "choir", 7.0, .46), (78, "choir", 6.0, .34)]:
        add(p, kind, s, "held", n, length, f, attack=.10, release=3.6, arc=(1.0, .62, .26), seed=n)
    for i, n in enumerate([50, 57, 62, 66, 69, 74, 78, 81, 86]):
        add(p, "gut", s + .055 * i, "gut", n, .56 - .02 * i, seed=i)
    add(p, "clay", s + .5, "clay", 86, .7)
    for at, n, f in [(4.2, 50, .62), (5.3, 57, .58), (6.4, 62, .62), (8.2, 64, .46), (9.3, 69, .50)]:
        add(p, "gut", s + at, "gut", n, f)
    add(p, "reed", s + 6.5, "reed", 50, 3.0, .42)
    for at, length, n, f in [(8.3, 1.0, 74, .34), (9.3, 1.1, 76, .36), (10.4, 2.6, 69, .34)]:
        add(p, "solo", s + at, "held", n, length, f, attack=.14, release=.9, arc=(.7, 1.0, .5))
    add(p, "clay", s + 9.4, "clay", 81, .5)
    return [gather, first, fall, giant, reveal, home]


# --- The ages of life ------------------------------------------------------------------------

def the_ages():
    """The journey through the ages (scripts/life), to its pictures. A chapter's piece begins with
    its low flight and has its great chord where the chapter's name comes (soundscape.gd CHAPTERS);
    what follows is for the rest there, as long as it lasts. The call of the fire goes through all
    of them: whole in the world before life, small in the sea, broad over the forest, in the minor
    through the hard age, and at last on gut alone, where the first hands work stone."""
    def part(name, length, tail=5.0):
        p = Piece("life_" + name, 1.0, tail=tail)
        p.length = length
        return p

    def blow(p, at, notes, force=.8, ring=2.6):
        """A great chord: its lowest notes struck, the others let go one after another."""
        p.add("all", "great", at, "great", force, pitch=44.0)
        for i, (n, kind) in enumerate(notes):
            p.add("all", kind, at + .012 * i, "held", n, 2.4 + .35 * i, force * (.92 - .035 * i), attack=.10, release=ring, arc=(1.0, .64, .28), seed=n)

    # Round the planet, while hundreds of millions of years go by: two pieces that never settle, so
    # that either can stop wherever the next place comes into view. In three stems: the first
    # flights have hardly a voice, the last ones the whole orchestra.
    race = Piece("life_race", .42, "Dm7 Dm7 Bbmaj7 C Am7 Dm7 Bbmaj7 F/A Gm7 Asus4 Dm7 A7sus4", tail=4)
    race.bass(range(0, 12), (.50, .66), ("basses",), every=1)
    race.bass(range(0, 12), (.40, .52), ("sub",))
    race.drive(range(0, 12), (.40, .60), [0, 0, 2, 0, 3, 0, 2, 1], low=38)
    race.drive(range(0, 1), .28, [2, 4, 3, 4, 5, 4, 3, 4], low=50, kind="violas")
    race.drive(range(4, 12), (.30, .50), [2, 4, 3, 4, 5, 4, 3, 4], low=50, kind="violas")
    race.pad(range(0, 1), .26, (None, "horns", "horns", None), attack=.25, release=.5)
    race.pad(range(2, 12), (.28, .48), (None, "horns", "horns", None), attack=.25, release=.5)
    race.arpeggio(range(0, 12), (.44, .58), [0, 2, 3, 4, 5, 4, 3, 2, 4, 3, 5, 6, 5, 4, 3, 1], low=50)
    race.drums(range(0, 1), .24, "X..x..x.")
    race.drums(range(1, 12), (.28, .44), "X..x..x.X..x.xx.X..x..x...xxX.x.")
    race.drums(range(0, 12), (.24, .40), "X.......", kind="great")
    race.drums(range(0, 12), (.15, .24), ".xX..x.x..X..xX.", kind="seeds")
    line = "D5:1 A5:1 D6:2  D6:1 C6:1 A5:2  G5:1 C6:1 E6:2  E6:1 D6:1 C6:2  A5:1 D6:1 F6:2  F6:1.5 E6:.5 D6:2  C6:2 A5:2  Bb5:1 D6:1 G5:2  D6:2 E6:2  F6:1 E6:1 D6:2  E6:2.5 C6:.5 A5:1"
    race.sing(line, 1, .52)
    race.sing(line, 1, .46, ("seconds",), up=-12)
    race.sing("D4:4  D4:2 F4:2  E4:4  C4:2 E4:2  F4:4  D4:2 F4:2  F4:4  D4:2 G4:2  E4:4  F4:4  E4:4", 1, .46, ("horns",))

    rise = Piece("life_rise", .42, "D D/F# G A Bm7 G D/F# Em7 G/B A Bm7 A7sus4", tail=4)
    rise.bass(range(0, 12), (.50, .66), ("basses",), every=1)
    rise.bass(range(0, 12), (.40, .52), ("sub",))
    rise.drive(range(0, 12), (.38, .58), [0, 2, 1, 2, 3, 2, 1, 2], low=38)
    rise.drive(range(0, 3), (.36, .30), [3, 4, 2, 4, 5, 4, 2, 4], low=50, kind="violas")
    rise.drive(range(4, 12), (.30, .50), [3, 4, 2, 4, 5, 4, 2, 4], low=50, kind="violas")
    rise.pad(range(0, 12), (.26, .48), (None, "horns", "horns", None), attack=.25, release=.5)
    rise.arpeggio(range(0, 5), (.62, .56), [0, 2, None, 3, 2, None, 4, 3], low=50, kind="violas")
    rise.arpeggio(range(0, 5), (.60, .56), [0, None, None, 1, None, None, 2, None], low=38, kind="celli")
    rise.arpeggio(range(5, 12), (.48, .60), [0, 2, 3, 5, 4, 3, 5, 6], low=50)
    rise.drums(range(0, 12), (.24, .42), "X..x..x.X.xx..x.X..x..x.X...x.xx")
    rise.drums(range(0, 1), .50, "X.......", kind="great")
    rise.drums(range(1, 12), (.25, .40), "X.......", kind="great")
    rise.drums(range(5, 12), (.12, .18), "..X...x...X..x..", kind="seeds")
    # The lower voices lead it off; the high ones join, and take it over.
    rise.sing("D5:1 A5:1 D6:2  B5:1 G5:1 D6:2  C#6:1.5 B5:.5 A5:2  F#5:1 B5:1 D6:2", 1, .58, ("seconds", "horns"), up=-12)
    rise.sing("C#6:1.5 B5:.5 A5:2  F#5:1 B5:1 D6:2", 3, .38)
    line = "E6:1.5 D6:.5 B5:2  A5:1 F#5:1 D6:2  G5:1 B5:1 E6:2  D6:1.5 C#6:.5 B5:2  C#6:1 E6:1 A5:2  B5:1 D6:1 F#6:2  E6:2.5 C#6:.5 A5:1"
    rise.sing(line, 5, .52)
    rise.sing(line, 5, .46, ("seconds",), up=-12)
    rise.sing("D4:4  D4:2 G4:2  E4:4  F#4:2 D4:2  G4:4  F#4:2 D4:2  E4:4  D4:2 G4:2  E4:4  F#4:4  E4:4", 1, .46, ("horns",))

    # The world we made: what it is known by, one sight after another. One to three of them, so
    # every two bars have somewhere to go.
    q = Piece("ages_world", .84, "D5 D5 G/D G/D Dadd9 Dadd9 Gmaj7 Gmaj7 Bm7 Bm7 G G D/F# D/F# Em7 Em7 Gadd9 Gadd9 Asus4 A A A", bar=2, tail=5)
    q.pad(range(0, 8), (.42, .54), ("celli", "violas", "violas", "seconds"), attack=.8, release=1.0)
    q.pad(range(8, 22), (.58, .68))
    q.pad(range(4, 22), (.24, .46), (None, "choir", "choir", "choir"), attack=1.0, release=1.2)
    q.bass(range(0, 22, 2), (.48, .62), ("basses", "sub"), attack=.4, release=2.4)
    q.bass(range(8, 22), .40, ("celli",))
    q.arpeggio(range(0, 8), (.40, .48), [0, None, 2, 3, None, 4, 3, None])
    q.arpeggio(range(8, 22), (.46, .56), [0, 2, 3, 5, 4, 3, 2, 3])
    q.drums(range(8, 22), (.22, .36), "X.....x.", kind="great")
    q.drums(range(12, 22), (.20, .32), "X..x..x.")
    q.sing("D4:1 A4:1 D5:2  E5:1 A5:1.5 G5:.5 F#5:1  G5:1 D5:2 B4:1  A4:3 -:1", 0, .54, ("horns", "solo"))
    # The high voice leads, lets the low ones answer, and comes back.
    high = "D5:1 F#5:1 B5:2  D6:1.5 B5:.5 G5:2  -:4  G5:1 B5:1 E6:2  D6:2 B5:1 G5:1  A5:1 B5:1 C#6:6"
    q.sing(high, 8, .60)
    q.sing(high, 8, .38, ("seconds", "cello"), up=-12)
    q.sing("F#4:2 D4:2  G4:4  A4:1 F#4:1 D4:2  G4:2 E4:2  D4:4  E4:4  E4:4", 8, .52, ("horns",))
    q.sing("A4:1 F#4:1 D4:2", 12, .54, ("cello",))
    world = part("world", q.length)
    world.take(q, 0)

    # The first life. In over the sea, under it at 6.7, and the name at 8.6: half the orchestra
    # stays above. What lives here is small, and so is the call.
    q = Piece("ages_sea", .86, "Em9 Bm7 Bm7 Gmaj7 A7sus4 Dadd9 Dadd9 G/D G/D Bm7 Bm7 Gmaj7 Gmaj7 Em9 Em9 A7sus4 A7sus4 Dadd9 G/D Dadd9 Dadd9", bar=2, tail=6)
    q.pad(range(0, 4), (.44, .58), ("celli", "violas", "violas", "seconds"), attack=.5, release=.32, tremble=.35)
    q.pad(range(5, 21), (.25, .23), ("celli", "violas", None, None), attack=1.2, release=1.6)
    q.pad(range(7, 21), (.30, .27), (None, "choir", "choir", None), attack=1.5, release=1.8)
    q.bass(range(0, 4), .54, ("basses", "sub"), attack=.3)
    q.bass(range(4, 21), (.46, .30), ("sub",), attack=.9, release=1.4)
    q.arpeggio(range(0, 4), (.44, .36), [0, 2, 3, 4])
    q.arpeggio(range(7, 19), (.24, .20), [0, None, 3, None, 5, None, 4, 6, None, 2, None, 5, None, 3, None, None], low=62, skip=.2)
    q.arpeggio(range(5, 21), (.36, .30), [0, None, None, None, 2, None, None, None], low=50)
    q.sing("B3:1 F#4:1  B4:2  D5:1 B4:1", 1, .56, ("seconds", "cello"))
    q.sing("D4:1 A4:1  D5:3 -:1  E5:1 A4:1  G4:2  F#4:1 A4:1  D5:2  -:2  B4:1 D5:1  E5:2.5 D5:.5  B4:2 A4:3 -:1  D4:1 A4:1  D5:4", 5, .31, ("reed", "solo"))
    q.sing("-:2 D6:2 -:2 G6:2 -:2 B5:2 -:2 F#6:2 -:2 E6:2 -:2 A6:2 -:2 D6:2", 7, .24, ("clay",))
    for i, n in [(6, 86), (11, 90), (16, 88)]:
        q.add("voice", "stars", i * 1.72, "held", n, 7.5, .38, attack=2.4, release=3.2, seed=i)
    sea = part("sea", q.length, 6)
    sea.take(q, 0)
    sea.add("all", "great", 7.1, "great", .34, pitch=36.0)

    # A changing atmosphere: the bloom from 6.5, up out of it at 26, and at 32.5 the day comes round
    # the planet's edge through air that was not there before.
    q = Piece("ages_air", .8125, "Em9 A7sus4 Dadd9 G/D Bm7 Gmaj7 F#m7 Gmaj7 Em7 Asus4 Dadd9 Gadd9 D/F# A7sus4 Dadd9 Dadd9", tail=6)
    q.pad(range(0, 2), (.42, .40), attack=.6, release=.9)
    q.pad(range(2, 8), (.28, .40), ("celli", "violas", "violas", None), attack=1.0, release=1.2)
    q.pad(range(8, 10), (.48, .70), attack=.8, release=.5, arc=(.7, .9, 1.0))
    q.pad(range(8, 10), (.36, .56), (None, "choir", "choir", "choir"), attack=1.2, release=.6, arc=(.6, .9, 1.0))
    q.pad(range(10, 16), (.62, .32))
    q.pad(range(10, 15), (.50, .28), (None, "choir", "choir", "choir"), attack=.5, release=1.6)
    q.bass(range(0, 16), (.44, .40), ("basses", "sub"), attack=.5, release=.9)
    q.arpeggio(range(2, 8), (.34, .46), [0, 3, 2, 4, 3, 5, 4, 2], step=.5, low=62, skip=.15)
    q.arpeggio(range(2, 8), (.24, .36), [0, None, 1, None, 2, None, 1, None], low=50, kind="violas")
    q.arpeggio(range(8, 10), (.42, .60), [0, 1, 2, 3, 4, 5, 6, 7, 1, 2, 3, 4, 5, 6, 7, 8], step=.25, low=50)
    q.arpeggio(range(10, 15), (.56, .32), [0, 2, 3, 5, 4, 3, 5, 4])
    q.drive(range(8, 10), (.26, .52), [0, 2, 1, 2], step=.25, low=50, kind="violas")
    q.drums(range(8, 10), (.22, .46), "X...x.x.", kind="great")
    q.sing("G4:1 B4:1 F#5:2  E5:2 D5:2", 0, .46, ("violins", "solo"))
    q.sing("-:1 D5:1 E5:1 F#5:1  G5:1.5 F#5:.5 D5:2  -:1 B4:1 D5:1 F#5:1  A5:1.5 G5:.5 D5:2  -:1 C#5:1 E5:1 A5:1  B5:2.5 A5:.5 F#5:1", 2, .42, ("reed",))
    q.sing("-:4 B5:2 D6:2 -:4 F#6:2 B5:2 -:2 E6:2 -:2 F#6:2", 2, .38, ("clay",))
    q.sing("E5:1 G5:1 B5:2  D6:2 E6:2", 8, .62)
    q.sing("F#6:3 E6:1", 10, .55)
    q.sing("D6:1.5 B5:.5 G5:2  A5:1 F#5:1 D5:2  E5:2 D5:2  D5:4", 11, .62)
    q.sing("F#6:3 E6:1  D6:1.5 B5:.5 G5:2  A5:1 F#5:1 D5:2  E5:2 D5:2  D5:4", 10, .52, ("seconds", "horns"), up=-12)
    air = part("air", q.length, 6)
    air.take(q, 0)
    air.add("all", "surge", 28.9, "surge", 3.2, .68)
    blow(air, 32.5, [(26, "sub"), (38, "brass"), (50, "brass"), (57, "horns"), (62, "horns")], .62)

    # What the sea made of life: down to it and through the surface at 5.6, small cells that hold
    # together, then bodies that swim. It ends on the way up: the shore's own piece takes its last
    # chord on at 17.6.
    q = Piece("ages_dive", .70, "Em9 A7sus4", tail=2)
    q.pad(range(0, 2), (.42, .54), attack=.5, release=.35)
    q.bass(range(0, 2), (.46, .54), ("basses", "sub"), attack=.3)
    q.arpeggio(range(0, 2), (.44, .48), [0, 2, 3, 4, 5, 4, 3, 2])
    q.sing("G4:1 B4:1 E5:2  D5:1.5 B4:.5 A4:2", 0, .50)
    deep = part("deep", 17.6, 6)
    deep.take(q, 0)
    q = Piece("ages_deep", .75, "Bm7 Em9 Gmaj7 D/F#", tail=5)
    q.pad(range(0, 4), (.24, .36), ("celli", "violas", None, None), attack=1.1, release=1.2)
    q.pad(range(1, 4), (.22, .38), (None, None, "choir", "choir"), attack=1.4, release=1.2)
    q.bass(range(0, 4), (.42, .48), ("sub",), attack=.8, release=1.0)
    q.bass(range(2, 4), (.30, .42), ("basses",), attack=.5, release=.6)
    q.arpeggio(range(0, 2), (.26, .34), [0, None, 3, None, 5, None, 4, 6], low=62, skip=.15)
    q.arpeggio(range(1, 4), (.34, .50), [0, 2, 3, 2, 4, 3, 2, 3], low=50, skip=.05)
    q.arpeggio(range(2, 4), (.34, .46), [0, None, 2, None, 1, None, 2, None], low=38, kind="celli")
    q.drums(range(2, 4), (.14, .24), "X..x..x.")
    q.sing("-:1 D5:.5 F#5:.5 A5:2  B5:1.5 G5:.5 E5:2", 0, .34, ("reed",))
    q.sing("-:2 F#6:2 -:2 B5:2 -:2 D6:2", 0, .28, ("clay",))
    q.sing("D5:1 G5:1 B5:2  A5:1 F#5:1 D5:2", 2, .46, ("solo", "seconds"))
    deep.take(q, 5.6)
    deep.add("all", "great", 5.9, "great", .30, pitch=36.0)

    # Life ventures onto land: up through the shallows, out with a wave at 7, green a finger high
    # at the name (10 s), and at 15 the first steps.
    q = Piece("ages_shore", .625, "G D/F# Em7 Asus4 Dadd9 G/D D/F# Em7 G Asus4 Bm7 Gmaj7 D/F# Em7 Asus4 Dadd9 Dadd9", tail=6)
    q.pad(range(0, 3), (.44, .54), attack=.4, release=.7)
    q.pad(range(3, 17), (.32, .30), ("celli", "violas", "violas", None), attack=.9, release=1.1)
    q.bass(range(0, 3), (.48, .54), ("basses", "sub"))
    q.bass(range(3, 4), .32, ("basses",))
    q.bass(range(4, 17), (.34, .30), ("basses",), attack=.5, release=.8)
    q.arpeggio(range(0, 3), (.44, .52), [0, 2, 3, 4, 5, 4, 3, 2])
    q.arpeggio(range(3, 17), (.36, .32), [0, None, 2, None, 3, None, 2, 4], skip=.1)
    q.arpeggio(range(7, 15), (.36, .40), [0, 2, None, 1, None, 2, 3, None, 0, None, 2, None, 1, 2, None, None], low=43, kind="celli")
    q.arpeggio(range(8, 15), (.22, .28), [None, None, 3, None, None, 4, None, 2], low=62, kind="violas")
    q.drums(range(0, 3), (.24, .34), "X..x..x.")
    q.drums(range(9, 15), .09, "x..x..x.x.....x.", kind="seeds")
    q.sing("B4:1 D5:1 G5:2  F#5:1.5 E5:.5 D5:2  E5:1 G5:1 B5:2", 0, .54)
    q.sing("A5:2 E5:2", 3, .38, ("solo",))
    q.sing("-:2 B4:2  A4:4", 5, .29, ("solo", "reed"))   # out of the way of the first steps
    q.sing("D4:1 A4:1 D5:2  E5:1 D5:1 -:2  -:4  -:4  D5:1 B4:.5 D5:.5 G5:2  E5:1.5 D5:.5 A4:2  B4:1 D5:1 F#5:2  E5:1 D5:1 B4:2  A4:1 D5:1 F#5:1 A5:1  G5:1.5 F#5:.5 E5:2  D5:2 E5:2  D5:4", 4, .42, ("solo", "reed"))
    q.sing("-:4 -:4 -:2 F#6:2 -:4 -:2 D6:2 -:4 -:2 B5:2 -:4 -:2 A6:2", 4, .34, ("clay",))
    shore = part("shore", q.length, 6)
    shore.take(q, 0)
    # The first animal, out of the water: two steps, and it stops to see; two more; and one.
    for at, n, f in [(14.60, 43, .74), (14.83, 47, .56), (15.78, 50, .66), (15.97, 54, .52), (16.86, 45, .62)]:
        shore.add("all", "pizz", at, "pizz", "celli", n, f, seed=int(at * 10))
        shore.add("all", "gut", at + .01, "gut", n + 12, f * .55, seed=int(at * 10))

    # A world takes root, the middle of it all. High over the land as the green comes in; down
    # among it at 10.4, where the tune breaks out and runs with the flight; the name at 25.
    q = Piece("ages_green", .65, "Bm7 Gmaj7 D/A Asus4", tail=1)
    q.pad(range(0, 4), (.42, .66), attack=.6, release=.5)
    q.pad(range(1, 4), (.34, .56), (None, "choir", "choir", "choir"), attack=1.0, release=.5)
    q.bass(range(0, 4), (.46, .64), ("basses", "sub"))
    q.arpeggio(range(0, 4), (.42, .56), [0, 2, 3, 4, 5, 4, 3, 2])
    q.drive(range(1, 4), (.28, .58), [0, 2, 1, 2], step=.25, low=38)
    q.drive(range(2, 4), (.26, .50), [0, 2, 1, 3], step=.25, low=50, kind="violas")
    q.drums(range(1, 4), (.20, .48), "X...x...", kind="great")
    q.sing("F#4:2 B4:2  D5:2 G5:2  F#5:2 A5:2  D6:2 E6:2", 0, .54)
    roots = part("roots", 46.0, 6)
    roots.take(q, 0)
    roots.add("all", "surge", 7.3, "surge", 3.05, .9)
    q = Piece("ages_run", 14.6 / 24, "D D/F# Gadd9 G/B Bm7 A G D/F# Em7 G/B Asus4 A", bar=2, tail=1)
    q.pad(range(0, 12), (.58, .72), attack=.15, release=.4)
    q.pad(range(4, 12), (.36, .56), (None, "choir", "choir", "choir"), attack=.4, release=.7)
    q.bass(range(0, 12), (.58, .70), ("basses", "sub"), attack=.10)
    q.bass(range(0, 12), (.40, .52), ("celli",), every=1)
    q.drive(range(0, 10), (.44, .60), [0, 2, 1, 2, 3, 2, 1, 2], step=.25, low=50, kind="violas")
    q.drive(range(10, 11), .50, [0, 2, 1, 2], step=.5, low=50, kind="violas")
    q.arpeggio(range(0, 10), (.52, .64), [0, 2, 3, 4, 5, 6, 5, 4], step=.25)
    q.arpeggio(range(10, 12), (.60, .50), [0, None, 2, None, 3, None, 4, None, 0, 2, 3, 4, None, None, None, None], step=.25)
    q.drums(range(0, 10), (.40, .52), "X..x..x.X.xx..x.X..x..x.X..x.xx.", step=.25)
    q.drums(range(10, 11), .34, "X...x...", step=.25)
    q.drums(range(0, 11), (.26, .40), "X...", kind="great")
    q.drums(range(0, 8), .28, ".xXx..Xx", step=.25, kind="seeds")
    q.drums(range(8, 10), (.20, .10), ".xXx", step=.25, kind="seeds")
    line = "D5:.5 A5:.5 D6:1  D6:.5 C#6:.5 A5:1  B5:1 G5:.5 A5:.5  B5:.5 D6:1.5  F#5:.5 B5:.5 D6:1  E6:1 C#6:1  D6:1.5 B5:.5  A5:2  G5:.5 B5:.5 E6:1  D6:1 G5:1  D6:1 E6:1  C#6:1.7 -:.3"
    q.sing(line, 0, .68)
    q.sing(line, 0, .54, ("seconds", "solo"), up=-12)
    q.sing("D4:1 F#4:1  A4:2  G4:2  D4:2  F#4:1 D4:1  E4:2  G4:2  F#4:2  G4:1 E4:1  D4:2  E4:2  E4:2", 0, .56, ("horns",))
    roots.take(q, 10.4)
    roots.add("all", "great", 10.4, "great", .74, pitch=46.0)
    roots.add("all", "surge", 21.9, "surge", 2.85, .52)
    q = Piece("ages_grown", .80, "D G/D Dadd9 G/D Bm7 Gmaj7", tail=5)
    q.pad(range(0, 6), (.52, .26), ("celli", "violas", "violas", "seconds"), attack=.4, release=1.4)
    q.pad(range(0, 6), (.42, .22), (None, "choir", "choir", None), attack=.8, release=1.8)
    q.bass(range(0, 6), (.50, .28), ("basses", "sub"), attack=.2, release=1.0)
    q.arpeggio(range(0, 6), (.48, .26), [0, 2, 3, 5, 4, 3, 2, 3], skip=.1)
    q.sing("D6:3 A5:1  B5:1.5 A5:.5 G5:2  F#5:4", 0, .58)
    q.sing("-:4 -:4 D4:1 A4:1 D5:2  E5:1 A4:1 B4:2  D5:2 F#5:2  D5:4", 0, .40, ("solo", "reed"))
    roots.take(q, 25.0)
    blow(roots, 25.0, [(26, "sub"), (38, "brass"), (45, "brass"), (50, "brass"), (57, "horns"), (62, "horns"), (66, "horns"), (74, "violins")], .96, 3.2)
    roots.add("all", "great", 25.03, "great", .85, pitch=36.0, seed=3)

    # A world under pressure: the call in the minor, over the land that was taken; the name at
    # 14.6, where life held on, and it is one fiddle's.
    # Before the leap (7.3) the tune stops and leaves the low voices alone.
    q = Piece("ages_hard", .9125, "Dm Bbmaj7 Gm7 Asus4 Dm Bbmaj7 F/A C Gm7 Bbmaj7 Dsus4 Dsus2", tail=6)
    q.pad(range(0, 1), .50, ("celli", "violas", "violas", "seconds"), attack=.6, release=.8, tremble=.55)
    q.pad(range(1, 2), .56, ("celli", "violas", "violas", "seconds"), attack=.6, release=.3, arc=(1.0, .85, .30), tremble=.55)
    q.pad(range(2, 4), (.58, .60), ("celli", "violas", "violas", "seconds"), attack=.10, release=.8, tremble=.55)
    q.pad(range(4, 12), (.30, .34), ("celli", "celli", "violas", None), attack=1.0, release=1.3)
    q.pad(range(8, 12), (.20, .30), (None, "choir", "choir", None), attack=1.4, release=1.8)
    q.bass(range(0, 4), (.70, .70), ("basses", "sub"))
    q.bass(range(4, 12), (.42, .34), ("basses", "sub"), attack=.6, release=1.0)
    q.bass(range(0, 3), .60, ("brass",), low=26, attack=.5, release=.7)
    q.drive(range(0, 1), .42, [0, None, 0, 0, 1, None, 0, 2], step=.5, low=38)
    q.drive(range(1, 2), .50, [0, None, 0, 0, 1, 0, None, None], step=.5, low=38)   # held back for the leap
    q.drive(range(2, 3), .54, [0, None, 0, 0, 1, None, 0, 2], step=.5, low=38)
    q.arpeggio(range(4, 12), (.34, .30), [0, None, 2, None, 3, None, 2, None], low=50, skip=.1)
    q.drums(range(0, 4), (.52, .30), "X.....x.", kind="great")
    q.sing("D4:1 A4:1 D5:2  F5:1 A5:1.5 G5:.5 -:1  G5:1 D5:1 Bb4:2  A4:4", 0, .60, ("violins", "seconds"))
    q.sing("D4:1 A3:1 D4:2  F4:2 D4:1 -:1  D4:2 G4:2  E4:4", 0, .56, ("horns",))
    q.sing("D4:1 A4:1 D5:2  F5:1 A5:2 G5:1  F5:1 D5:1 A4:2  C5:3 G4:1  Bb4:1 D5:1 G5:2  F5:1.5 E5:.5 D5:2  E5:2 A4:2  D5:4", 4, .44, ("solo",))
    q.sing("-:4 -:2 A5:2 -:4 -:2 E6:2 -:4 -:2 F6:2 -:4 A6:4", 4, .32, ("clay",))
    hard = part("hard", q.length, 6)
    hard.take(q, 0)
    hard.add("all", "great", 7.3, "great", .62, pitch=40.0)
    for n, kind in [(31, "basses"), (31, "brass"), (43, "brass"), (50, "horns")]:
        hard.add("all", kind, 7.3, "held", n, 1.2, .62, attack=.05, release=1.8, arc=(1.0, .6, .3), seed=n)

    # The first intelligent life. Down to the camp by 12.6; the call as it always was, on gut, with
    # room round it for the sound of the stones. At 25.2 somebody learns it: two notes, a stop, and
    # then all three. From 34.7 the view opens on the land they will know, and at 40.95 it is all there.
    q = Piece("ages_home", .7875, "Bm7 Gmaj7 D/A Asus4 D5 D5 G/D Dadd9 Bm7 G/D Dadd9 Gadd9 Asus4 D G/D Dadd9 D5", tail=6)
    q.pad(range(0, 4), (.48, .34), attack=.6, release=1.0)
    q.pad(range(4, 11), (.22, .32), ("celli", "violas", None, None), attack=1.4, release=1.6)
    q.pad(range(11, 13), (.44, .68), attack=.7, release=.4, arc=(.7, .9, 1.0))
    q.pad(range(11, 13), (.36, .58), (None, "choir", "choir", "choir"), attack=.9, release=.5, arc=(.6, .9, 1.0))
    q.pad(range(13, 17), (.56, .24))
    q.pad(range(13, 16), (.46, .26), (None, "choir", "choir", "choir"), attack=.4, release=2.0)
    q.bass(range(0, 4), (.50, .40), ("basses", "sub"))
    q.bass(range(4, 11), .28, ("basses",), attack=1.0, release=1.2)
    q.bass(range(11, 17), (.54, .32), ("basses", "sub"))
    q.arpeggio(range(0, 3), (.44, .34), [0, 2, 3, 4, 5, 4, 3, 2])
    q.arpeggio(range(11, 12), (.44, .52), [0, 1, 2, 3, 4, 5, 6, 7], step=.5)
    q.arpeggio(range(12, 13), .58, [0, 1, 2, 3, 4, 5, 6, 7, 2, 3, 4, 5, 6, 7, 8, 9], step=.25)
    q.bass(range(11, 13), (.34, .50), ("brass",), low=38, attack=1.2, release=.4, arc=(.4, .8, 1.0))
    q.arpeggio(range(13, 16), (.50, .26), [0, 2, 3, 5, 4, 3, 2, 3], skip=.1)
    q.drums(range(11, 13), (.24, .44), "X...x.x.", kind="great")
    q.sing("F#5:1 B5:1 D6:2  B5:1.5 A5:.5 G5:2  F#5:1 A5:1 D5:2  E5:4", 0, .46, ("violins", "solo"))
    q.sing("D3:1 A3:1 D4:2", 4, .60, ("gut",))
    q.sing("E4:1 A4:1 G4:2  D4:2 A3:2", 6, .42, ("gut",))
    q.sing("-:4  D4:1 A4:1 D5:2  E5:1 D5:1 B4:2  A4:3 -:1", 4, .38, ("solo", "reed"))
    q.sing("D4:1 A4:1 -:2  D4:1 A4:1 D5:2", 8, .46, ("gut",))
    q.sing("-:4 -:2 B4:2  A4:2 F#4:2", 8, .34, ("solo", "reed"))
    q.sing("D5:1 G5:1 B5:2  A5:2 E6:2  D6:3 A5:1  B5:1 A5:1 G5:2  F#5:4", 11, .66)
    q.sing("D5:1 G5:1 B5:2  A5:2 E6:2", 11, .48, ("seconds", "horns"), up=-12)
    q.sing("D6:3 A5:1  B5:1 A5:1 G5:2  F#5:4", 13, .60, ("seconds", "horns"), up=-12)
    q.sing("D4:1 A4:1 D5:2", 16, .48, ("gut",))
    home = part("home", q.length, 6)
    home.take(q, 0)
    home.add("all", "surge", 38.05, "surge", 2.7, .30)
    blow(home, 40.95, [(26, "sub"), (38, "brass"), (50, "brass"), (57, "horns"), (62, "horns"), (66, "horns"), (74, "violins")], .84, 3.4)
    return [race, rise, world, sea, air, deep, shore, roots, hard, home]


# --- The world -------------------------------------------------------------------------------

def before_life():
    """Part One, a planet with nobody on it: the first line, given time."""
    p = Piece("before_life", .98, "Dadd9 Dadd9 G/D D Bm7 Gmaj7 D/F# Asus4 Em9 G D Cadd9 G/B Dadd9 Gmaj7 A7sus4 D D", tail=6)
    p.pad(range(0, 18), (.36, .46), ("celli", "violas", "violas", None), attack=1.1, release=1.3)
    p.pad(range(4, 16), (.26, .44), (None, None, "choir", "choir"), attack=1.6, release=1.8)
    p.pad(range(8, 16), .34, (None, None, None, "seconds"), attack=1.0, release=1.2)
    p.bass(range(0, 18), (.36, .42), ("basses", "sub"), attack=.8, release=1.2)
    p.arpeggio(range(0, 4), .40, [0, None, 2, None, 3, None, None, None])
    p.arpeggio(range(4, 12), (.38, .46), [0, None, 2, 3, None, 5, 4, None])
    p.arpeggio(range(12, 18), (.44, .32), [0, None, 2, None, 3, 4, None, None])
    p.arpeggio(range(8, 14), .22, [None, None, None, 6, None, None, 7, None], low=62)
    p.drums(range(8, 16), (.16, .24), "X.......", step=1, kind="great")
    p.sing("D4:1 A4:1 D5:2  E5:1 A5:1 G5:2  D5:2 A4:2  -:2 F#5:2  D5:2 B4:2  A4:3 -:1  D5:2 E5:2", 1, .44, ("solo", "reed"))
    p.sing("G5:2 F#5:1 E5:1  D5:3 B4:1  A4:4  C5:1 E5:1 G5:2  D5:2 B4:1 G4:1  A4:2 E5:2  F#5:1 G5:1 D5:2  D5:2 E5:2", 8, .46)
    p.sing("B3:4  D4:4  F#4:2 A4:2  G4:4  G4:2 D4:2  E4:4  B3:2 D4:2  E4:4", 8, .36, ("horns",), stem="ground")
    p.sing("D4:1 A4:1 D5:4", 16, .40, ("solo", "reed"))
    p.sing("-:4 D6:4 -:4 A5:4 -:4 B5:4 -:4 E6:4 -:4 -:4 F#6:4 E6:4 -:4 A5:4 -:4 D6:4 -:4 A6:4", 0, .45, ("clay",))
    for i, n in [(1, 86), (5, 90), (9, 83), (13, 88)]:
        p.add("voice", "stars", i * p.bar * p.beat, "held", n, 9, .5, attack=3, release=3.5, seed=i)
    return [p]


def deep_water():
    """The third line, as a slow turning in three: seas, tides, rivers finding their way."""
    p = Piece("deep_water", .61, "G G C G Em7 Cadd9 D D G/B C Am7 D Em Bm7 C D C Am7 Dsus4 G", bar=6, tail=5)
    p.pad(range(0, 8), (.32, .46), ("celli", "violas", "violas", None))
    p.pad(range(8, 16), (.48, .58))
    p.pad(range(16, 20), (.48, .34), ("celli", "violas", "violas", None))
    p.pad(range(8, 20), (.24, .38), (None, None, "choir", "choir"), attack=1.2, release=1.4)
    p.bass(range(0, 20), (.36, .48), ("basses", "sub"))
    p.bass(range(8, 16), .34, ("celli",))
    p.arpeggio(range(0, 8), (.42, .50), [0, 2, 3, 4, 3, 2], step=1, low=43)
    p.arpeggio(range(8, 16), (.46, .54), [0, 2, 3, 5, 4, 3, 1, 3, 4, 6, 5, 3], step=.5, low=43)
    p.arpeggio(range(16, 20), (.48, .34), [0, 2, 3, 4, 3, 2], step=1, low=43)
    p.arpeggio(range(4, 18), .34, [0, None, None, 2, None, None], step=1, low=38, kind="celli")
    p.drums(range(8, 16), (.22, .32), "X..x.x", step=1)
    p.drums(range(8, 16), .22, ".xx.xx", step=1, kind="seeds")
    p.sing("G3:1 D4:2 G4:3  A4:2 D5:1 A5:3  G5:3 E5:3  D5:5 -:1  B4:2 E5:1 G5:3  E5:2 D5:1 C5:3  A4:2 D5:1 F#5:3  E5:3 D5:3", 0, .48, ("solo", "reed"))
    p.sing("D5:2 G5:1 B5:3  A5:2 G5:1 E5:3  C5:2 E5:1 A5:3  F#5:3 A4:3  G5:2 F#5:1 E5:3  D5:3 F#5:3  E5:2 D5:1 C5:3  D5:3 A4:3", 8, .58)
    p.sing("G4:3 B4:3  E4:6  E4:3 C4:3  D4:6  B3:3 E4:3  F#4:6  G4:3 E4:3  F#4:3 D4:3", 8, .42, ("cello",), stem="ground")
    p.sing("G4:3 E5:3  C5:3 A4:3  G4:3 A4:3  G4:6", 16, .44, ("solo", "reed"))
    p.sing("-:6 D6:6 -:6 B5:6 -:6 -:6 A5:6 -:6 G6:6 -:6 E6:6 -:6 B6:6 -:6 G6:6 -:6 -:6 E6:6 -:6 G6:6", 0, .42, ("clay",))
    return [p]


def hearth():
    """The first line again, warm, with people round it."""
    p = Piece("hearth", .64, "D D C G D D C G Bm A G D/F# Em G Asus4 A D D C G Bm Gmaj7 Asus4 A D D", tail=5)
    p.pad(range(0, 8), (.28, .42), ("celli", "violas", "violas", None))
    p.pad(range(8, 16), (.44, .54))
    p.pad(range(16, 24), (.56, .60))
    p.pad(range(24, 26), (.48, .34), ("celli", "violas", "violas", None))
    p.pad(range(16, 24), (.34, .42), (None, None, "choir", "choir"), attack=.8, release=1.0)
    p.bass(range(0, 26), (.36, .52), ("basses",))
    p.bass(range(16, 24), .40, ("celli", "sub"))
    p.arpeggio(range(0, 26), (.46, .54), [0, 3, 2, 3, 1, 3, 2, 4, 0, 3, 2, 5, 4, 3, 2, 1])
    p.arpeggio(range(8, 24), (.24, .34), [None, None, 4, None, None, 5, None, 6], low=62)
    p.arpeggio(range(2, 26), (.32, .46), [0, None, None, 2, None, None, 1, None], low=38, kind="celli")
    p.drums(range(2, 8), (.22, .32), "X..x..x.")
    p.drums(range(8, 24), (.32, .44), "X..x..x.X.xx..x.")
    p.drums(range(8, 24), .30, ".x.x.xXx", kind="seeds")
    p.drums(range(16, 24), .24, "X.......", kind="great")
    p.sing("A4:1 B4:1  D5:1.5 E5:.5 F#5:1 A5:1  G5:.5 F#5:.5 E5:1 D5:2  E5:1 G5:1 C5:1 D5:1  B4:3 A4:1", 3.5, .50, ("solo", "reed"))
    p.sing("D5:1 F#5:1 B5:2  A5:1 E5:1 C#5:2  B4:1 D5:1 G5:1.5 F#5:.5  F#5:1 D5:1 A4:2  G4:1 B4:1 E5:2  D5:1 B4:1 G5:2  E5:2 D5:1 E5:1  A4:3 -:1", 8, .56)
    tune_high = "D5:1 A5:1 D6:2  A5:1 F#5:1 A5:2  G5:1 E5:1 G5:2  B5:1 A5:.5 G5:.5 D5:2  F#5:1 B5:1 D6:1 B5:1  A5:.5 G5:.5 D5:1 B4:2  D5:2 E5:2  C#5:2 E5:2"
    p.sing(tune_high, 16, .64)
    p.sing(tune_high, 16, .40, ("seconds", "solo"), up=-12)
    p.sing("B3:2 D4:2  E4:2 C#4:2  D4:2 B3:2  A3:2 D4:2  B3:2 G3:2  B3:2 D4:2  D4:4  C#4:4", 8, .44, ("cello",), stem="ground")
    p.sing("F#4:4  A4:2 F#4:2  E4:2 G4:2  D4:4  D4:2 F#4:2  B3:2 D4:2  D4:4  E4:2 C#4:2", 16, .42, ("horns",), stem="ground")
    p.sing("D5:4", 24, .46, ("solo", "reed"))
    p.sing("A5:4 -:4 G5:4 -:4 -:4 A5:4 -:4 B5:4 F#6:4 -:4 -:4 A6:4 -:4 -:4 E6:4 -:4 D6:4 -:4 G6:4 -:4 B6:4 -:4 E6:4 -:4 D6:4 -:4", 0, .40, ("clay",))
    return [p]


def long_night():
    """The second line, in A minor: a lone fiddle and the low strings. For the hard seasons."""
    p = Piece("long_night", .88, "Am Am Fmaj7 C/E Dm7 Am Em7 Em7 F G Am C/G Dm7 F Esus4 Em Am Fmaj7 Am/E Am", tail=6)
    p.pad(range(0, 20), (.36, .44), ("celli", "celli", "violas", None), attack=.9, release=1.1)
    p.pad(range(8, 16), (.38, .48), (None, None, None, "seconds"), attack=.9, release=1.1)
    p.pad(range(4, 20), (.20, .34), (None, "choir", "choir", None), attack=1.4, release=1.6)
    p.bass(range(0, 20), (.40, .46), ("basses", "sub"), attack=.5, release=.9)
    p.arpeggio(range(0, 8), .38, [0, None, 2, 3, None, 4, 3, None], low=45)
    p.arpeggio(range(8, 16), (.40, .48), [0, 2, 3, 4, 5, 4, 3, 2], low=45)
    p.arpeggio(range(16, 20), (.40, .28), [0, None, 2, 3, None, 4, None, None], low=45)
    p.drums(range(8, 16), (.18, .28), "X.....x.", kind="great")
    p.sing("A3:1 E4:1 A4:2  C5:1 E5:2 D5:1  C5:1 A4:1 E4:2  G4:3 E4:1  F4:1 A4:1 D5:2  C5:1.5 B4:.5 A4:2  B4:2 G4:1 D5:1  B4:3 -:1", 0, .50, ("solo",))
    p.sing("A3:4  C4:2 B3:2  A3:4  G3:4  A3:2 F3:2  E3:4  G3:4  G3:2 B3:2", 0, .38, ("cello",), stem="ground")
    p.sing("A4:1 C5:1 F5:2  D5:1 B4:1 G5:2  E5:3 C5:1  G5:1 E5:1 C5:2  D5:1 F5:1 A5:2  A5:1 G5:.5 F5:.5 C5:2  B4:2 A4:2  G4:2 B4:2", 8, .54)
    p.sing("A4:1 C5:1 F5:2  D5:1 B4:1 G5:2  E5:3 C5:1  G5:1 E5:1 C5:2  D5:1 F5:1 A5:2  A5:1 G5:.5 F5:.5 C5:2  B4:2 A4:2  G4:2 B4:2", 8, .36, ("cello",), up=-12)
    p.sing("A4:2 E5:2  C5:1 B4:.5 A4:.5 E4:2  A4:2 E4:2  A3:4", 16, .44, ("solo", "reed"))
    p.sing("-:4 E6:4 -:4 -:4 -:4 A5:4 -:4 B5:4 -:4 -:4 E6:4 -:4 -:4 C6:4 -:4 B5:4 -:4 -:4 E6:4 -:4", 0, .36, ("clay",))
    return [p]


def the_long_walk():
    """The fourth line, on foot: generations moving over the land."""
    p = Piece("long_walk", .60, "C C Am7 F C G Am F Dm7 Am F G Em Am F G C Am F Dm7 F G Am G F Dsus4 C C", tail=5)
    p.pad(range(0, 8), (.30, .42), ("celli", "violas", "violas", None))
    p.pad(range(8, 28), (.44, .56))
    p.pad(range(16, 26), (.32, .42), (None, None, "choir", "choir"), attack=.8, release=1.0)
    p.bass(range(0, 28), (.38, .52), ("basses",))
    p.bass(range(16, 26), .40, ("sub",))
    p.arpeggio(range(0, 28), (.44, .54), [0, 2, 3, 4, 2, 5, 4, 3], low=48)
    p.arpeggio(range(8, 26), (.22, .32), [None, 5, None, None, 6, None, 4, None], low=60)
    p.arpeggio(range(4, 28), (.36, .48), [0, None, 2, None, 0, None, 1, 2], low=36, kind="celli")
    p.drums(range(2, 8), (.24, .34), "X.x.X.xx")
    p.drums(range(8, 26), (.32, .44), "X.x.X.xxX.xxX.x.")
    p.drums(range(8, 26), .30, "xXxxxXxx", kind="seeds")
    p.drums(range(16, 26), .26, "X.......", kind="great")
    p.sing("C5:1 G5:1 E5:2  D5:1 B4:1 G4:2  C5:1 E5:1 A5:2  G5:.5 F5:.5 C5:1 A4:2  D5:1 F5:1 A5:1 F5:1  E5:3 C5:1  A4:1 C5:1 F5:2  D5:3 -:1", 4, .52, ("solo", "reed"))
    p.sing("G5:1 B5:1 E5:2  C6:1 B5:.5 A5:.5 E5:2  F5:1 A5:1 C6:2  B5:1 A5:.5 G5:.5 D5:2  E5:1 G5:1 C6:2  A5:1 E5:1 C5:2  F5:1 G5:.5 A5:.5 C5:2  D5:2 F5:1 E5:1"
           "  C5:1 F5:1 A5:2  G5:1 D5:1 B4:2  C5:1 D5:.5 E5:.5 A5:2  G5:2 D5:2  A5:1 G5:.5 F5:.5 C5:2  A4:2 D5:2  E5:1 D5:1 C5:2", 12, .60)
    p.sing("B3:2 G3:2  A3:2 C4:2  C4:2 A3:2  B3:2 D4:2  E4:4  C4:2 E4:2  A3:2 C4:2  D4:2 A3:2  C4:4  D4:2 B3:2  E4:2 C4:2  B3:2 D4:2  C4:2 A3:2  G3:2 A3:2  G3:4", 12, .42, ("horns", "cello"), stem="ground")
    p.sing("-:4 G5:4 -:4 A5:4 -:4 -:4 E6:4 -:4 -:4 C6:4 -:4 D6:4 G6:4 -:4 A6:4 -:4 E6:4 -:4 C6:4 -:4 A6:4 -:4 E6:4 -:4 F6:4 -:4 G6:4 -:4", 0, .40, ("clay",))
    return [p]


def answers():
    """Two short chords under what the world has to tell: good news, and bad."""
    good, bad = Piece("answer_good", 1.0, tail=0), Piece("answer_bad", 1.0, tail=0)
    good.length, good.tail = 3.0, 3.5
    bad.length, bad.tail = 3.0, 3.5
    for i, (n, kind) in enumerate([(38, "basses"), (50, "celli"), (57, "violas"), (62, "violas"), (69, "seconds"), (74, "violins"), (76, "violins")]):
        good.add("all", kind, .10 * i, "held", n, 2.6, .46, attack=.7, release=2.4, arc=(.6, 1.0, .5), seed=i)
    good.add("all", "choir", .3, "held", 69, 2.4, .40, attack=.9, release=2.4)
    for i, (n, kind) in enumerate([(38, "basses"), (45, "celli"), (50, "celli"), (53, "violas"), (57, "violas"), (62, "seconds")]):
        bad.add("all", kind, .08 * i, "held", n, 2.6, .46, attack=.6, release=2.4, arc=(.8, 1.0, .4), seed=i)
    bad.add("all", "horns", .2, "held", 50, 1.8, .34, attack=.5, release=1.8)
    return [good, bad]


PIECES = {"field": the_field, "mark": the_mark, "film": the_formation, "ages": the_ages, "before_life": before_life, "deep_water": deep_water, "hearth": hearth, "long_night": long_night,
          "long_walk": the_long_walk, "answers": answers}


# --- Rendering ---------------------------------------------------------------------------------

def _bus(job):
    name, stem, kind, notes = job
    first, out = o.bus(kind, notes)
    return name, stem, kind, first, (out * MIX[kind]).astype(np.float32)


def _write(path: Path, stereo: np.ndarray, rate: int = o.RATE) -> None:
    with wave.open(str(path), "wb") as f:
        f.setparams((2, 2, rate, 0, "NONE", "PCM"))
        f.writeframes((np.clip(stereo.T, -1, 1) * 32767).round().astype("<i2").tobytes())


def _blender() -> str:
    for path in [os.environ.get("BLENDER", ""), r"C:\Program Files (x86)\Steam\steamapps\common\Blender\blender.exe", "blender"]:
        if path == "blender" or path and Path(path).exists():
            return path
    return "blender"


ENCODE = """
import aud, sys
for line in open(sys.argv[-1], encoding="utf-8"):
    a, b = line.rstrip("\\n").split("|")
    aud.Sound.file(a).write(b, int(sys.argv[-2]), aud.CHANNELS_STEREO, aud.FORMAT_S16, aud.CONTAINER_OGG, aud.CODEC_VORBIS, 112000, 4096)
"""


def encode(pairs: list, rate: int = o.RATE) -> None:
    """Writes each (wav, ogg) pair's Ogg file."""
    with tempfile.TemporaryDirectory() as folder:
        script, files = Path(folder) / "encode.py", Path(folder) / "files.txt"
        script.write_text(ENCODE, encoding="utf-8")
        files.write_text("".join(f"{a}|{b}\n" for a, b in pairs), encoding="utf-8")
        subprocess.run([_blender(), "--background", "--factory-startup", "--python-exit-code", "1", "--python", str(script), "--", str(rate), str(files)],
                       check=True, stdout=subprocess.DEVNULL)


def main() -> None:
    args = sys.argv[1:]
    mixes = None
    if "--mix" in args:
        k = args.index("--mix")
        mixes = Path(args[k + 1])
        mixes.mkdir(parents=True, exist_ok=True)
        del args[k:k + 2]
    names = args or list(PIECES)
    groups = [PIECES[name]() for name in names]
    pieces = [p for g in groups for p in g]
    OUT.mkdir(parents=True, exist_ok=True)
    # Each instrument's part in short spans, which are quick to put through the hall.
    jobs = []
    for p in pieces:
        for (stem, kind), notes in p.notes.items():
            notes.sort(key=lambda n: n[0])
            step = max(6, 72 // o.VOICES[kind]["players"]) if kind in o.VOICES else 48
            jobs += [(p.name, stem, kind, notes[i:i + step]) for i in range(0, len(notes), step)]
    size = {p.name: round(o.RATE * (p.length + p.tail)) for p in pieces}
    made = {}
    with ProcessPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) - 4)) as pool:
        for name, stem, kind, first, out in pool.map(_bus, jobs):
            stems = made.setdefault(name, {"_each": {}})
            for where, key in ((stems, stem), (stems["_each"], kind)):
                whole = where.setdefault(key, np.zeros((2, size[name]), np.float32))
                n = min(out.shape[1], size[name] - first)
                whole[:, first:first + n] += out[:, :n]
    with tempfile.TemporaryDirectory() as folder:
        todo = []
        for called, group in zip(names, groups):
            # The parts of the film are one piece: one loudness for all.
            whole = {p.name: sum(made[p.name][s] for s in made[p.name] if s != "_each") for p in group}
            gain = 10 ** ((LOUD.get(called, ELSE_LOUD) - o.loudness(np.concatenate(list(whole.values()), axis=1))) / 20)
            for p in group:
                peak = float(np.abs(whole[p.name]).max()) * gain
                each = made[p.name].pop("_each")
                print(f"{p.name:12} {p.length:6.2f}+{p.tail:.1f} s  peak {peak:.2f}  loudness {o.loudness(whole[p.name] * gain):6.1f}  "
                      + ("  ".join(f"{k} {o.loudness(v * gain):.0f}" for k, v in sorted(each.items())) if mixes else ""), flush=True)
                fade = np.minimum(1, np.arange(whole[p.name].shape[1])[::-1] / (.6 * o.RATE)) ** 1.5
                # A great blow may pass full scale for an instant: it is rounded off, not cut.
                hold = lambda x: np.where(np.abs(x) > .7, np.sign(x) * (.7 + .28 * np.tanh((np.abs(x) - .7) / .28)), x)
                for stem, x in made[p.name].items():
                    file = p.name if stem == "all" else f"{p.name}_{stem}"
                    _write(Path(folder) / (file + ".wav"), hold(x * gain * fade))
                    todo.append((Path(folder) / (file + '.wav'), OUT / (file + '.ogg')))
                if mixes:
                    _write(mixes / (p.name + ".wav"), hold(whole[p.name] * gain * fade))
        encode(todo)
    lengths = OUT / "lengths.json"
    known = json.loads(lengths.read_text()) if lengths.exists() else {}
    known.update({p.name: round(p.length, 3) for p in pieces})
    lengths.write_text(json.dumps(known, indent="\t", sort_keys=True) + "\n", newline="\n")
    print("wrote", len(todo), "files")


if __name__ == "__main__":
    main()

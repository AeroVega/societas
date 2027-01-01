"""The Phase 7 report, The Dawn of Peoples: one self-contained page, paired.csv and results.json, from checked and
sealed lanes only (dawn_study.py). `python dawn_report.py` writes them to the phase7 folder of the queue."""
import base64
import csv
import json
import math
import re
from pathlib import Path

import campaign
import dawn_study as study
import figures as f
import protocol
import screening
from figures import Raw, esc, num
from village_report import SCRIPT, STYLE as BASE_STYLE, markdown, med, section, spread

ARMS = list(study.RULES)
SAY = {"control": "The game now", "ground": "ground", "branch": "ground + branch", "gradual": "ground + gradual", "all": "All three", "refined": "Refined ecology"}
PANEL = {"main": "Main panel: the six seeds it was made on", "wide": "Wide panel: 24 seeds it had never seen", "long": "Long panel: to year 1800"}
HOMES = (("bands", "On the move"), ("camps", "In camps"), ("settled_camps", "In camps all year"), ("villages", "In villages"))
# In these orders, each part of a bar beside colours that everyone can tell from its own.
LIVINGS = (("gathering", "Gathering"), ("herding", "Herding"), ("mixed", "Some gardens"), ("fishing", "Fishing"), ("farming", "Farming"))
LIVING_COLOURS = ("t3", "t1", "t4", "t2", "t5")
REASONS = (("pressure", "Short of food at home"), ("autonomy", "A place of their own"), ("opportunity", "Better ground"),
           ("resilience", "Not all in one place"), ("exploration", "To see beyond"))
COSTS = ("the journey", "what they were not sure of", "what they had built")
STAYS = (("few", "Too few to part"), ("lately", "Parted lately"), ("hungry", "No food for the way"), ("nowhere", "No free place would feed them"),
         ("content", "Reasons do not outweigh the costs"))
EVENTS = (("founded", "New communities founded"), ("scouts_home", "Scouting parties home"), ("scouts_lost", "Scouting parties lost"), ("moved", "Camps moved for good"),
          ("village", "Became a lasting village"), ("unsettled", "Let its houses go"), ("gave_up", "Left its village to live by camps"), ("gardens", "First gardens"),
          ("farming", "Half its work in fields"), ("gardens_left", "Gave its gardens up"), ("helped", "Sent food to hungry kin"), ("rejoined", "Joined kin again"),
          ("ended", "Died out"))
YEARS = study.YEARS

STYLE = BASE_STYLE + """
:root{--yellow:#f2a600;--pink:#ee7fac}@media(prefers-color-scheme:dark){:root{--yellow:#d28e05;--pink:#e24d8b}}
.line.all{stroke:var(--rounds)}.all,.refined{--c:var(--rounds)}.ground{--c:var(--yellow)}.branch{--c:var(--rounds)}.gradual{--c:var(--both)}.together{--c:var(--fission)}
.t1{fill:var(--yellow);--c:var(--yellow)}.t2{fill:var(--rounds);--c:var(--rounds)}.t3{fill:var(--pink);--c:var(--pink)}.t4{fill:var(--both);--c:var(--both)}.t5{fill:var(--fission);--c:var(--fission)}
.shore{fill:none;stroke:var(--land1);stroke-linecap:round}.home{stroke:var(--card);stroke-width:.8}.way{stroke:var(--soft);stroke-width:1;stroke-opacity:.45;fill:none}
td:nth-child(2){white-space:nowrap}
.join{stroke:var(--line);stroke-width:3}.strip{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,250px),1fr));gap:10px;margin-bottom:14px}
.bar{fill:var(--rounds)}.whisker{stroke:var(--ink)}
"""


# --- What is read -------------------------------------------------------------------------------------

class Panel:
    def __init__(self, name):
        self.name, self.results, self.states, self.lanes = name, {}, {}, []
        for lane in study.lanes_of([name]):
            c, rows = study.checked(lane)
            self.lanes.append((lane, c, rows))
            for row in rows:
                key = row["arm"], row["result"]["seed"]
                self.results[key], self.states[key] = row["result"], row["state"]
        self.arms = [a for a in ARMS if any(a == k for k, _ in self.results)]
        self.seeds = sorted({s for _, s in self.results})
        self.samples = {k: screening.flat_samples(r["metrics"]) for k, r in self.results.items()}
        self.values = {a: {s: study.values(self.results[a, s]) for s in self.seeds} for a in self.arms}
        self.pairs = {a: study.pairs_of(self.values, a) for a in self.arms if a != "control"}

    def track(self, arm, fn, seed=None):
        seeds = [seed] if seed is not None else self.seeds
        years = sorted(set.intersection(*(set(self.samples[arm, s]) for s in seeds)))
        return [(y, med([fn(self.samples[arm, s][y]) for s in seeds])) for y in years]

    def last(self, arm, seed):
        return self.samples[arm, seed][max(self.samples[arm, seed])]

    def table(self, rows):
        def cells(name, key, unit=""):
            get = key if callable(key) else (lambda a, s: self.values[a][s].get(key))
            return [name, *(spread([get(a, s) for s in self.seeds], unit) for a in self.arms)]
        return f.table(["Median over seeds (range)", *(SAY[a] for a in self.arms)], [cells(*r) for r in rows], range(1, len(self.arms) + 1))


def places(result, year):
    """[(lat, lon, people, home 0 to 3, share of work in fields, id)] at a sampled year."""
    rows = dict(result["metrics"]["places"])[year]
    out = []
    for row in filter(None, rows.split(";")):
        lat, lon, people, home, fields, who, *_ = row.split(",")
        out.append((float(lat), float(lon), float(people), int(home), float(fields), int(who)))
    return out


def told(result):
    """The model's own history as dicts, oldest first."""
    out = []
    for row in filter(None, result["metrics"]["dawn"]["events"].split(";")):
        v = row.split(",")
        e = dict(year=float(v[0]), what=v[1], group=int(v[2]), other=int(v[3]), start=(float(v[4]), float(v[5])), end=(float(v[6]), float(v[7])) if v[6] else None,
                 people=float(v[8]), food=float(v[9]), sea=v[10] == "1")
        if e["what"] == "founded":
            e.update(reason=v[11], reasons=[float(x) for x in v[12:17]], costs=[float(x) for x in v[17:20]], here=float(v[20]), there=float(v[21]))
        out.append(e)
    return out


def shares(sample, prefix, names):
    total = max(sample["population.total"], 1)
    return {k: sample[f"early.{prefix}.{k}.people"] / total for k, _ in names}


def food_share(kind):
    return lambda s: s[f"early.food.{kind}"] / max(sum(s[f"early.food.{k}"] for k in ("grain", "wild", "fish", "herd")), 1e-9) if s["year"] else None


# --- Pictures -----------------------------------------------------------------------------------------

def key(items):
    return '<p class="legend">' + "".join(f'<span><i class="key {cls}"></i>{esc(n)}</span>' for cls, n in items) + "</p>"


TWO = key((("control", SAY["control"]), ("all", "The experimental model")))


def chart(tracks, title, unit="", log=False, marks=(), w=360, h=230, high=None, end=500):
    every = [v for t in tracks.values() for _, v in t if v is not None and (v > 0 or not log)]
    low, top = 0, high or max(every, default=1) or 1
    if log:
        low, top = 10 ** math.floor(math.log10(min(every))), 10 ** math.ceil(math.log10(top) - 1e-9)
    x, y = f.Axis(0, end, 52, w - 12), f.Axis(low, top, h - 38, 14, log)
    body, points = f.frame(x, y, w, h, unit), []
    for arm, line in tracks.items():
        line = [(t, v) for t, v in line if v is not None and (v > 0 or not log)]
        if line:
            body.append(f'<path class="line {arm}" d="M{"L".join(f"{x(t):.1f} {y(v):.1f}" for t, v in line)}"/>')
            points += [(x(t), y(v), None, f"{SAY[arm]}, year {t}: {num(v, unit)}") for t, v in line]
    for arm, year in dict(marks).items():
        if year is not None:
            at = min(tracks[arm], key=lambda p: abs(p[0] - year))[1]
            body.append(f'<circle class="grain {arm}" cx="{x(year):.1f}" cy="{y(at):.1f}" r="4.5"/>')
            points.append((x(year), y(at), None, f"{SAY[arm]}: half the food is grain in year {year}"))
    return f"<figure><figcaption>{esc(title)}</figcaption>{f.svg(w, h, body, points, title)}</figure>"


def dumbbells(p, name, title, arm="all"):
    """A row a seed: the game now and the model, joined."""
    rows = sorted(p.seeds, key=lambda s: -p.values[arm][s][name])
    w, h, step = 520, 22 * len(rows) + 44, 22
    x = f.Axis(0, max(p.values[a][s][name] for a in ("control", arm) for s in rows) * 1.05, 76, w - 60)
    body, points = [], []
    for t in x.ticks(6):
        body += [f'<line class="grid" x1="{x(t):.1f}" x2="{x(t):.1f}" y1="4" y2="{h - 34}"/>', f.text(x(t), h - 18, num(t), "tick", "middle")]
    for i, s in enumerate(rows):
        y, a, b = 4 + step * (i + .5), p.values["control"][s][name], p.values[arm][s][name]
        body += [f.text(66, y + 4, f"Seed {s}", "label", "end"), f'<line class="join" x1="{x(a):.1f}" x2="{x(b):.1f}" y1="{y}" y2="{y}"/>',
                 f'<circle class="dot control" cx="{x(a):.1f}" cy="{y}" r="4.5"/>', f'<circle class="dot {arm}" cx="{x(b):.1f}" cy="{y}" r="4.5"/>',
                 f.text(x(max(a, b)) + 9, y + 4, "signal" if p.pairs[arm][s]["signal"] else "", "tick")]
        points += [(x(a), y, None, f"Seed {s}, the game now: {num(a)}"), (x(b), y, None, f"Seed {s}, the model: {num(b)}")]
    return f"<figure><figcaption>{esc(title)}</figcaption>{f.svg(w, h, body, points, title)}</figure>"


class Atlas:
    """The part of a seed's world that anyone lives in, in every arm asked for, on the outline of its habitable regions."""
    def __init__(self, results, years):
        seen = [q for r in results for y in years for q in places(r, y)]
        lats, lons = [q[0] for q in seen], [q[1] for q in seen]
        # Longitudes about their own middle, so that a country across the date line stays in one piece.
        s, c = sum(math.sin(math.radians(v)) for v in lons), sum(math.cos(math.radians(v)) for v in lons)
        self.mid = math.degrees(math.atan2(s, c))
        self.flat = math.cos(math.radians(max(-70, min(70, (min(lats) + max(lats)) / 2))))
        xs = [self.turn(v) * self.flat for v in lons]
        pad = max(4.0, 0.12 * max(max(xs) - min(xs), max(lats) - min(lats)))
        self.x0, self.y1 = min(xs) - pad, max(lats) + pad
        self.k = min(340 / (max(xs) - min(xs) + 2 * pad), 300 / (max(lats) - min(lats) + 2 * pad))
        self.w, self.h = 340, max(120, self.k * (max(lats) - min(lats) + 2 * pad))
        self.land = "".join(f"M{x:.1f} {y:.1f}h.01" for lat, lon, _, counts, *_ in results[0]["metrics"]["history"]["regions"] if counts
                            for x, y in [self(lat, lon)] if -20 <= x <= self.w + 20 and -20 <= y <= self.h + 20)

    def turn(self, lon):
        return (lon - self.mid + 180) % 360 - 180

    def __call__(self, lat, lon):
        return (self.turn(lon) * self.flat - self.x0) * self.k, (self.y1 - lat) * self.k

    def draw(self, result, year, title, ways=False):
        body, points, rows = [f'<path class="shore" style="stroke-width:{2.1 * self.k:.1f}" d="{self.land}"/>'], [], places(result, year)
        if ways:
            for e in told(result):
                if e["what"] == "founded" and e["year"] <= year + 1:
                    (a, b), (c, d) = self(*e["start"]), self(*e["end"])
                    body.append(f'<path class="way" d="M{a:.1f} {b:.1f}L{c:.1f} {d:.1f}"/>')
        for lat, lon, people, home, fields, who in sorted(rows, key=lambda q: -q[2]):
            x, y = self(lat, lon)
            cls = "t4" if home < 2 else "t5" if fields >= .5 else "t2"
            r = max(2.2, min(8, 1.1 * people ** .22))
            body.append(f'<circle class="home {cls}" cx="{x:.1f}" cy="{y:.1f}" r="{r:.1f}"/>')
            what = f"{-who} communities" if who < 0 else ("A camp" if home < 2 else "A camp lived in all year" if home == 2 else "A village")
            points.append((x, y, None, f"{what}, {num(people)} people, {num(fields, 'share')} of work in fields"))
        if len(points) > 400:
            points = points[:400]
        return (f'<figure><figcaption>{esc(title)}<small>{num(sum(q[2] for q in rows))} people in {sum(1 if q[5] >= 0 else -q[5] for q in rows):,} communities</small></figcaption>'
                f"{f.svg(self.w, round(self.h), body, points, title)}</figure>")


MAP_KEY = key((("dot t4", "Camp"), ("dot t2", "Lived in all year, under half its work in fields"), ("dot t5", "Half its work or more in fields")))


def effect_dots(p, measures):
    """For each measure: what each part adds, a dot a seed and a line at the median."""
    parts = []
    for name, title in measures:
        rows = [r for r in study.effects(p.values, name).values() if r]
        if not rows:
            continue
        high = max(abs(v) for r in rows for v in r.values()) or 1
        w, left = 520, 120
        x, body, points = f.Axis(-high, high, left, w - 140), [], []
        body.append(f'<line class="axis" x1="{x(0):.1f}" x2="{x(0):.1f}" y1="4" y2="116"/>')
        for i, (k, said) in enumerate((("ground", "ground"), ("branch", "branch"), ("gradual", "gradual"), ("together", "the two together"))):
            y, vals = 18 + 28 * i, [r[k] for r in rows]
            body.append(f.text(left - 10, y + 4, said, "label", "end"))
            for v in vals:
                body.append(f'<circle class="dot {k}" cx="{x(v):.1f}" cy="{y}" r="4.5"/>')
                points.append((x(v), y, None, f"{said}: {v:+,.4g}"))
            m = med(vals)
            body += [f'<line class="mid" x1="{x(m):.1f}" x2="{x(m):.1f}" y1="{y - 10}" y2="{y + 10}"/>',
                     f.text(w - 128, y + 4, f"{'+' if m > 0 else ''}{num(m)} ({sum(v > 0 for v in vals)} up, {sum(v < 0 for v in vals)} down)", "value")]
        body += [f.text(x.a, 134, f"−{num(high)}", "tick", "middle"), f.text(x(0), 134, "0", "tick", "middle"), f.text(x.b, 134, num(high), "tick", "middle")]
        parts.append(f"<figure><figcaption>{esc(title)}</figcaption>{f.svg(w, 140, body, points, title)}</figure>")
    return '<div class="wide">' + "".join(parts) + "</div>"


def stacks(rows, names, order):
    parts = [(k, n, c) for (k, n), c in zip(names, order)]
    return key([(c, n) for _, n, c in parts]) + f"<figure>{f.stack(rows, parts, left=200, row_h=26)}</figure>"


# --- The page -----------------------------------------------------------------------------------------

def verdicts(panels):
    rows = []
    for name in ("wide", "main"):
        p = panels[name]
        for arm in p.arms[1:][::-1]:
            d = study.verdict(p.pairs[arm])
            m = d["medians"]
            rows.append([PANEL[name].split(":")[0], SAY[arm], ("passes" if d["passes"] else "does not pass") + ("" if name == "wide" else " (not a test)"),
                         f'{d["signals"]} of {d["seeds"]}', f'{d["healthy"]} of {d["seeds"]}', d["collapse"], f'{m["before_grain"]:+.3g}', f'{m["regions_200"]:+.3g}',
                         f'{m["held_200"]:+.3g}', f'{m["held_500"]:+.3g}', f'{m["people_ratio"]:.2f}', d["slower"], f'{m["practices_500"]:+.3g}', f'{m["cpu_ratio"]:.2f}'])
    return f.table(["Panel", "Rules", "Declared rule", "Seeds with the signal", "Healthy seeds", "Collapses", "Regions before grain", "Regions by 200", "Held at 200",
                    "Held at 500", "People at 500, ×", "Slower seeds", "Practices at 500", "Processor time, ×"], rows, range(3, 14))


def pair_table(p):
    rows = []
    for seed in p.seeds:
        for arm in p.arms:
            v, d = p.values[arm][seed], p.pairs.get(arm, {}).get(seed)
            rows.append([seed, SAY[arm], "not by 500" if v["grain_year"] is None else v["grain_year"], v["before_grain"], *(v[f"regions_{y}"] for y in YEARS),
                         v["held_200"], v["held_500"], num(v["people_500"]), v["communities_500"], num(v["hunger_mean"], "share"), num(v.get("undone"), "share"),
                         v["practices_500"], f'{v["cpu_s"]:.0f}', "–" if d is None else "yes" if d["signal"] else "no",
                         "–" if d is None else ", ".join(d["unhealthy"] + ["slower"] * d["slower"]) or "none"])
    return "<details><summary>Every seed and rule, as numbers</summary>" + f.table(
        ["Seed", "Rules", "Grain year", "Regions before grain", *(f"By {y}" for y in YEARS), "Held at 200", "Held at 500", "People", "Communities", "Hungry, mean",
         "Undone", "Practices", "Processor s", "Signal", "Flags"], rows, range(2, 17)) + "</details>"


REGIONS = lambda s: s["expansion.inhabited.regions_ever"]


def land_section(panels):
    main, wide = panels["main"], panels["wide"]
    out = ["<h2>Land lived in</h2>", '<p class="soft">Regions are about 220 km across. “Before grain” counts regions first lived in while less than half of all food was grain, '
           "and to year 500 in a world that never got there.</p>", f"<h3>{PANEL['wide']}</h3>", TWO, '<div class="wide">',
           dumbbells(wide, "before_grain", "Regions lived in before grain"), dumbbells(wide, "held_200", "Regions held for 20 years, at year 200"), "</div>", pair_table(wide),
           f"<h3>{PANEL['main']}</h3>", '<p class="soft">Regions ever lived in. The dot marks the year half of all food is grain.</p>', TWO, '<div class="multi">']
    out += [chart({a: main.track(a, REGIONS, s) for a in ("control", "all")}, f"Seed {s}", marks={a: main.values[a][s]["grain_year"] for a in ("control", "all")}) for s in main.seeds]
    out += ["</div>", pair_table(main)]
    return "".join(out)


def maps_section(p):
    out = ["<h2>The same worlds, side by side</h2>", MAP_KEY, '<p class="soft">Each map shows the part of a world people reached. The grey discs are the regions people could live in, drawn as large as they are; the lines '
           "run from a community to the ones it founded. The left map is the game now, the others the experimental model.</p>"]
    for s in p.seeds:
        a, now = p.results["all", s], p.results["control", s]
        atlas = Atlas([a, now], (300,))
        out.append(f"<h3>Seed {s}</h3>" + '<div class="strip">' + atlas.draw(now, 200, "The game now, year 200") + atlas.draw(a, 100, "Year 100", True)
                   + atlas.draw(a, 200, "Year 200", True) + atlas.draw(a, 300, "Year 300", True) + "</div>")
    return "".join(out)


def life_section(p):
    pair = ("control", "all")

    def mean(arm, year, prefix, names):
        rows = [shares(p.samples[arm, s][year], prefix, names) for s in p.seeds]
        out = {k: sum(r[k] for r in rows) / len(rows) for k, _ in names}
        return {k: v / max(sum(out.values()), 1e-9) for k, v in out.items()}
    rows = [(f"Year {y}, {'game now' if a == 'control' else 'model'}", a, y) for y in (20, 50, 100, 200, 300, 500) for a in pair]
    out = ["<h2>How people lived</h2>", '<p class="soft">Shares of people, each seed counting the same. Wide panel.</p>', "<h3>What they lived from</h3>",
           '<p class="soft">By where most of a community\'s food came from that year. “Some gardens” means a tenth to a half of its work was in fields.</p>',
           stacks([(n, mean(a, y, "living", LIVINGS)) for n, a, y in rows], LIVINGS, LIVING_COLOURS), "<h3>How settled they were</h3>",
           stacks([(n, mean(a, y, "homes", HOMES)) for n, a, y in rows], HOMES, ("t1", "t4", "t2", "t5")), "<h3>People, food and health</h3>", TWO, '<div class="multi">',
           chart({a: p.track(a, lambda s: s["population.total"]) for a in pair}, "People (log scale)", log=True),
           chart({a: p.track(a, lambda s: s["early.communities"]) for a in pair}, "Communities (log scale)", log=True),
           chart({a: p.track(a, lambda s: s["early.size.median"]) for a in pair}, "People in the median community (log scale)", log=True),
           chart({a: p.track(a, food_share("grain")) for a in pair}, "Grain in all food", "share", high=1),
           chart({a: p.track(a, lambda s: s["early.hungry"]) for a in pair}, "People in hungry communities", "share"),
           chart({a: p.track(a, lambda s: s["technology.practices"]) for a in pair}, "Practices in use"), "</div>",
           p.table([*((f"People, year {y}", f"people_{y}") for y in YEARS), *((f"Median community, year {y}", f"size_{y}") for y in (100, 200, 500)),
                    ("First year half of all food is grain", "grain_year"), ("Hungry share, mean from year 100", "hunger_mean", "share"), ("Worst single year's loss", "worst_fall", "share"),
                    ("People who move with the seasons, year 100", "mobile_100", "share"), ("People who move with the seasons, year 200", "mobile_200", "share"),
                    ("In villages without fields, year 200", "unfarmed_villages_200", "share"), ("Ways of living held by a tenth of people, year 200", "ways_200"),
                    ("Ways of living held by a tenth of people, year 500", "ways_500"), ("Landmasses lived on, year 500", "landmasses_500"), ("Peoples, year 500", "peoples_500"),
                    ("Practices in use, year 200", "practices_200"), ("Practices in use, year 500", "practices_500"), ("Trade routes, year 500", "trade_500"),
                    ("Communities undone, of those founded", "undone", "share"), ("Processor seconds", "cpu_s"), ("Peak memory, MB", "memory_mb")])]
    return "".join(out)


def reasons_section(p):
    spans = ((0, 100), (100, 200), (200, 300), (300, 500))
    events = {s: told(p.results["all", s]) for s in p.seeds}
    rows, counts = [], []
    for a, b in spans:
        found = [e for ev in events.values() for e in ev if e["what"] == "founded" and a <= e["year"] < b]
        weight = [sum(e["reasons"][i] for e in found) for i in range(5)]
        rows.append((f"Years {a}–{b}", {k: w / max(sum(weight), 1e-9) for (k, _), w in zip(REASONS, weight)}))
        counts.append([f"{a}–{b}", f"{len(found):,}", *(f'{sum(e["reason"] == k for e in found):,}' for k, _ in REASONS), num(med([e["people"] for e in found])),
                       num(med([e["here"] for e in found])), num(med([e["there"] for e in found])), sum(e["sea"] for e in found)])
    last = [p.last("all", s) for s in p.seeds]
    out = ["<h2>Why people left, and why they stayed</h2>", "<h3>What weighed for leaving</h3>",
           '<p class="soft">Reasons add up; none is needed. Each bar shares out the weight of all reasons in every founding of those years. Wide panel.</p>',
           stacks(rows, REASONS, ("t5", "t2", "t4", "t1", "t3")),
           f.table(["Years", "Foundings", *(f"Strongest: {n.lower()}" for _, n in REASONS), "People who left, median", "Food a head at home", "Expected there", "Over water"], counts, range(1, 11)),
           '<p class="soft">Food a head is in years of need: 1 is enough. Every founding is counted.</p>']
    asked = [sum(s[f"early.model.stayed.{k}"] for s in last) for k, _ in STAYS]
    founded = sum(s["early.model.events.founded"] for s in last)
    out += ["<h3>What each yearly look came to</h3>", f.table(["Outcome", "Looks", "Share"], [["Founded a new community", f"{founded:,.0f}", num(founded / (sum(asked) + founded), "share")],
            *([n, f"{v:,.0f}", num(v / (sum(asked) + founded), "share")] for (_, n), v in zip(STAYS, asked))], (1, 2)),
            "<h3>Everything that happened to communities</h3>",
            f.table(["To year 500, a world", "Median (range)"], [[n, spread([s[f"early.model.events.{k}"] for s in last])] for k, n in EVENTS], (1,))]
    s = 22
    main = PANELS["main"]
    found = [e for e in told(main.results["all", s]) if e["what"] == "founded"]
    show = found[:8] + [e for e in found if e["reason"] == "pressure"][:2] + [e for e in found if e["sea"]][:2]
    out += [f"<h3>Some foundings in full: seed {s}</h3>", f.table(
        ["Year", "From", "New", "People", "Food a head there", "at home", "For", "Against"],
        [[f'{e["year"]:.0f}', e["group"], e["other"], f'{e["people"]:.0f}', num(e["there"]), num(e["here"]),
          ", ".join(f"{n.lower()} {v:.2f}" for v, (_, n) in sorted(zip(e["reasons"], REASONS), key=lambda q: -q[0]) if v >= .02),
          ", ".join(f"{n} {v:.2f}" for v, n in sorted(zip(e["costs"], COSTS), reverse=True) if v >= .02) or "nothing much"] for e in show], (0, 1, 2, 3, 4, 5))]
    return "".join(out)


def accounts_section(p):
    last = {s: p.last("all", s) for s in p.seeds}
    get = lambda k: (lambda s: last[s][f"early.model.{k}"])
    total_work = lambda s: sum(last[s][f"early.model.hands.{k}"] for k in ("gathering", "fields", "moving", "scouting"))
    rows = [("Founders", lambda s: p.values["all"][s]["founders"]), ("Born", get("accounts.born")), ("Died, of anything", get("accounts.deaths")), ("of them of hunger", get("accounts.hunger_deaths")),
            ("Lost scouting", get("people.scouts_lost")), ("In communities that died out", get("people.ended")), ("People at year 500", lambda s: p.values["all"][s]["people_500"]),
            ("Food eaten on the way to new places, years for one", get("accounts.fare")), ("Food left behind", get("accounts.left")), ("Food sent to hungry kin", get("accounts.helped")),
            ("Food spent on building", get("accounts.built")), ("Food spent on clearing ground", get("accounts.cleared"))]
    out = ["<h3>People, food and labour accounted for</h3>", f.table(["To year 500, a world, whole model, wide panel", "Median (range)"],
           [[n, spread([fn(s) for s in p.seeds])] for n, fn in rows]
           + [[f"Working years: {n}", spread([get(f"hands.{k}")(s) / total_work(s) for s in p.seeds], "share")] for k, n in
              (("gathering", "wild food"), ("fields", "fields and gardens"), ("moving", "moving, and carrying food home"), ("scouting", "scouting"))]
           + [["Largest share of people unaccounted for, at any sample", num(max(v["accounts"] for v in p.values["all"].values()), "share")]], (1,))]
    return "".join(out)


def long_section(p):
    pair = ("control", "all")
    out = [f"<h2>{PANEL['long']}</h2>", '<p class="soft">What becomes of the wider game. A run may end at its hour, and its line then ends there.</p>', TWO, '<div class="multi">']
    for name, title, log in (("population.total", "people (log scale)", True), ("expansion.inhabited.regions_ever", "regions ever lived in", False), ("technology.practices", "practices in use", False)):
        out += [chart({a: p.track(a, lambda s, n=name: s[n], seed) for a in pair}, f"Seed {seed}: {title}", log=log, end=1800) for seed in p.seeds]
    rows = []
    for s in p.seeds:
        end = min(max(p.samples[a, s]) for a in pair)
        for a in pair:
            q, r = p.samples[a, s], p.results[a, s]
            v = q[end]
            rows.append([s, SAY[a], max(q), end, num(v["population.total"]), f'{v["early.communities"]:,}', v["expansion.inhabited.regions_ever"], v["expansion.inhabited.landmasses_now"],
                         v["cultures.peoples"], v["technology.practices"], v["cultures.contacts.open_routes"], num(v["early.hungry"], "share"), num(food_share("grain")(v), "share"),
                         f'{r["resources"]["cpu_s"]:.0f}', f'{r["resources"]["peak_memory_mb"]:.0f}'])
    return "".join(out) + "</div>" + f.table(["Seed", "Rules", "Reached year", "Compared at", "People", "Communities", "Regions ever", "Landmasses", "Peoples", "Practices", "Trade routes",
                                               "Hungry", "Grain in food", "Processor s, whole run", "Peak MB"], rows, range(2, 15))


def constants():
    """The model's numbers with the words beside them, from the commit that ran."""
    text = campaign.git("show", f"{study.BUILD}:sim/core/include/societas/sim/dawn.h")
    return [[Raw(f"<code>{m[1]}</code>"), m[2].strip(), (m[3] or "").strip()] for m in re.finditer(r"^constexpr \w+ (k\w+) = ([^;]+);(?: *// (.*))?$", text, re.M)]


def scouting_only(panels):
    """The history kept with a run leaves scouting out once there is much of it. Refused if anything else is missing."""
    runs = 0
    for p in panels.values():
        for (arm, seed), result in p.results.items():
            last = p.last(arm, seed)
            if "early.model.events.founded" not in last:
                continue
            runs, kept = runs + 1, [e["what"] for e in told(result)]
            for k, _ in EVENTS:
                if "scouts" not in k and kept.count(k) != last[f"early.model.events.{k}"] and p.name != "long":
                    raise ValueError(f"{arm} {seed}: the history has {kept.count(k)} of {last[f'early.model.events.{k}']} '{k}'")
    return (f"The histories of all {runs} experimental runs hold every founding, move, joining and end to year 500. Scouting is counted in full and its trips are not all listed.")


def provenance(panels, build_commit=study.BUILD):
    rows, units = [], []
    for name in panels:
        for lane, c, done in panels[name].lanes:
            log = [json.loads(x) for x in (Path(study.station(lane).folder(c["campaign_id"])) / "log.jsonl").read_text(encoding="utf8").splitlines()]
            sent = [e for e in log if e["event"] == "dispatch"][-1]
            res = [r["result"]["resources"] for r in done]
            rows.append([c["campaign_id"], len(done), f'{sum(r["result"]["progress_years"] for r in done):,}', f'{sent["end"] - sent["start"]:.0f}', f'{sum(r["cpu_s"] for r in res):,.0f}',
                         f'{max(r["peak_memory_mb"] for r in res):.0f}', Raw(f"<code>{protocol.digest(c)}</code>")])
            for row in done:
                r = row["result"]
                units.append([r["work_unit_id"], r["progress_years"], f'{r["duration_s"]:.0f}', f'{r["resources"]["cpu_s"]:.0f}', Raw(f'<code>{r["metrics"]["state_hash"]}</code>'),
                              Raw(f'<code>{r["checksum"]}</code>')])
    build = next(iter(panels.values())).lanes[0][1]["build"]
    return (f'<p>Runner commit <code>{build_commit}</code>, {esc(build["platform"])}, {esc(build["compiler"])}, all on Laconia, three jobs at a time while other work went on beside them.</p>'
            + f.table(["Campaign", "Runs", "World-years", "Elapsed s", "Processor s", "Peak MB", "Manifest SHA-256"], rows, range(1, 6))
            + f"<p>{esc(scouting_only(panels))}</p>"
            + "<details><summary>Every work unit and its checksum</summary>" + f.table(["Work unit", "Years", "Wall s", "Processor s", "State", "Result SHA-256"], units, range(1, 4)) + "</details>")


EFFECTS = (("before_grain", "Regions before grain"), ("held_200", "Regions held at year 200"), ("held_500", "Regions held at year 500"), ("communities_200", "Communities, year 200"),
           ("grain_year", "Year half of all food is grain"), ("people_500", "People, year 500"), ("unfarmed_villages_200", "Share of people in villages without fields, year 200"),
           ("hunger_mean", "Share hungry, mean from year 100"))
PANELS = {}
DOC = study.HERE.parents[1] / "docs/sprints/dawn-of-peoples.md"


def prose(text):
    """The page's Markdown, with its pictures carried inside the report so that it can be moved."""
    out = []
    for n, part in enumerate(re.split(r"^!\[([^\]]*)\]\(([^)]+)\)$", text, flags=re.M)):
        if n % 3 == 0:
            out.append(markdown(part))
        elif n % 3 == 1:
            caption = part
        else:
            data = base64.b64encode((DOC.parent / part).read_bytes()).decode()
            out.append(f'<figure><img src="data:image/jpeg;base64,{data}" alt="{esc(caption)}" style="max-width:100%"><figcaption class="soft">{esc(caption)}</figcaption></figure>')
    return "".join(out)


def render(doc):
    main, wide = PANELS["main"], PANELS["wide"]
    return "".join([
        '<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">',
        f"<title>Societas: The Dawn of Peoples</title><style>{STYLE}</style></head><body><p class=\"soft\">Societas research station, Phase 7. An experiment: the game's own rules are unchanged.</p>",
        "<h1>Can peoples spread, settle and differ by themselves?</h1>", f'<div class="answer">{prose(section(doc, "Findings"))}</div>',
        "<h2>Against the rules declared before the runs</h2>", verdicts(PANELS),
        '<p class="soft">Differences are medians over seeds, each against the game as it is on the same seed. The wide panel with all three parts is the test. The main panel holds the seeds '
        "the model was made on: it explains, and proves nothing.</p>", land_section(PANELS), maps_section(main), life_section(wide), reasons_section(wide),
        "<h2>What each part does</h2>", '<p class="soft">Main panel. A dot is a seed. “ground” is measured against the game now, “branch” and “gradual” over ground, each averaged over the other being off '
        "and on. “The two together” is what both do beyond their sum. None can be measured without ground, and what is inside a part is not taken apart.</p>", effect_dots(main, EFFECTS),
        "<details><summary>All five sets of rules, as numbers</summary>", main.table([(n, k, "share" if k in ("unfarmed_villages_200", "hunger_mean") else "") for k, n in EFFECTS]
                                                                                     + [("Practices, year 500", "practices_500"), ("Communities undone, of those founded", "undone", "share"), ("Processor seconds", "cpu_s")]),
        "</details>", accounts_section(wide), long_section(PANELS["long"]), "<h2>Strengths and weaknesses</h2>", prose(section(doc, "Strengths and weaknesses")),
        "<h2>The model's numbers</h2>", "<details><summary>Every constant at the commit that ran</summary>", f.table(["Constant", "Value", "What it is"], constants()), "</details>",
        "<h2>Evidence</h2>", provenance(PANELS), f"<details><summary>The declaration, as sealed in every manifest</summary><pre>{esc(main.lanes[0][1]['predeclared']['criteria'])}</pre></details>",
        f'<div id="tip"></div><script>{SCRIPT}</script></body></html>'])


def main():
    guard = study.checked("guard")[1]
    for name in ("main", "wide", "long"):
        PANELS[name] = Panel(name)
    for row in guard:
        if row["result"]["metrics"] != PANELS["main"].results[row["arm"], 1]["metrics"]:
            raise ValueError("a guarded repeat differs from the main panel's run")
    pairs = [dict(panel=p.name, seed=s, arm=a, **p.values[a][s], **({"d_" + k if k in p.values[a][s] else k: " ".join(v) if isinstance(v, list) else v for k, v in p.pairs[a][s].items()}
                                                                    if a != "control" else {})) for p in (PANELS["main"], PANELS["wide"]) for s in p.seeds for a in p.arms]
    with (study.ROOT / "paired.csv").open("w", encoding="utf8", newline="") as fp:
        out = csv.DictWriter(fp, fieldnames=list(dict.fromkeys(k for row in pairs for k in row)))
        out.writeheader()
        out.writerows(pairs)
    judged = study.judge()
    protocol.write_atomic(str(study.ROOT / "results.json"), dict(
        runner=study.BUILD, judged=judged, effects={k: study.effects(PANELS["main"].values, k) for k, _ in EFFECTS}, runs=pairs))
    doc = DOC.read_text(encoding="utf8")
    (study.ROOT / "report.html").write_text(render(doc), encoding="utf8", newline="\n")
    print(json.dumps(judged, indent=1))


if __name__ == "__main__":
    main()

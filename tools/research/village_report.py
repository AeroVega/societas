"""The Phase 6 report, Before the Village: one self-contained page, paired.csv and results.json, from checked and
sealed panels only (before_village.py). `python village_report.py` writes them to the phase6 folder of the queue."""
import csv
import json
import math
from pathlib import Path

import figures as f
import before_village as study
import parameters
import protocol
import screening
from figures import Raw, esc, num

ARMS = list(study.ARMS)
SAY = {"control": "Control", "rounds": "A: rounds", "fission": "B: fission", "both": "A and B"}
PANEL = {"screen": "Level 6 screen, Tachi", "pilot": "Level 8 pilot, Laconia", "retest": "Level 6 retest, Tachi, 24 other seeds",
         "local": "Level 6 replicate, Laconia, 24 other seeds", "full": "Level 8 panel, Laconia, 8 other seeds"}
SOURCES = ("grain", "wild", "fish", "herd")
PARTED = {"few": "Too few people for two bands", "cooling": "Parted, or looked in vain, too recently", "unready": "Hungry, or no food to share",
          "unreachable": "No other ground within 12 days on foot", "taken": "All of it lived on", "poor": "Free ground, too poor",
          "no_better": "Free ground, no better than theirs", "opportunity": "Parted for open land", "pressure": "Parted because crowded"}
CHOICE = {"food": "Settle: fed all year here", "known_fields": "Settle: they hold a crop for it", "packed": "Settle: too many to move, and a crop grows",
          "dry": "Move: no sure water", "lean_season": "Move: short in an ordinary year", "lean_year": "Move: short in a lean year",
          "better": "Move: they would do better", "no_ground": "Neither would feed them"}


def med(values):
    return f.median([v for v in values if v is not None])


def spread(values, unit=""):
    values = [v for v in values if v is not None]
    if not values:
        return "–"
    return num(med(values), unit) + ("" if len(values) == 1 else f" ({num(min(values), unit)} to {num(max(values), unit)})")


# --- Pictures -----------------------------------------------------------------------------------------

def chart(tracks, title, unit="", log=False, marks=(), w=360, h=230, high=None):
    """{arm: [(year, value)]}, a line each with its name at the end of the page's legend; `marks`: {arm: grain year}."""
    every = [v for t in tracks.values() for _, v in t if v is not None and (v > 0 or not log)]
    top, low = high or max(every, default=1) or 1, 0
    if log:
        low, top = 10 ** math.floor(math.log10(min(every))), 10 ** math.ceil(math.log10(top) - 1e-9)
    x, y = f.Axis(0, 500, 52, w - 12), f.Axis(low, top, h - 38, 14, log)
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


def legend(more=""):
    return ('<p class="legend">' + "".join(f'<span><i class="key {a}"></i>{SAY[a]}</span>' for a in ARMS) + more + "</p>")


def world_map(result, v, title):
    """Every habitable region as a pale dot. Lived in before half the food was grain, or after."""
    land, dots, points = [[], []], [], []
    until = 500 if v["grain_year"] is None else v["grain_year"]
    for lat, lon, reach, counts, first, *_ in result["metrics"]["history"]["regions"]:
        if not counts:
            continue
        x, y = 260 + 1.4 * lon, 132 - 1.4 * lat
        land[int(reach >= 2)].append(f"M{x:.1f} {y:.1f}h.01")
        if first is not None:
            dots.append((first, f'<circle class="{"before" if first <= until else "after"}" cx="{x:.1f}" cy="{y:.1f}" r="3.4"/>'))
            points.append((x, y, None, f"First lived in in year {first}"))
    body = [f'<path class="land{i}" d="{"".join(p)}"/>' for i, p in enumerate(land)] + [d for _, d in sorted(dots, reverse=True)]
    return (f'<figure><figcaption>{esc(title)}<small>{v["before_grain"]} before grain, {v["regions_500"]} by year 500</small>'
            f"</figcaption>{f.svg(520, 264, body, points, title)}</figure>")


def effect_dots(panel, measures_):
    """For each measure: the effect of A, of B and their interaction, a dot a seed and a line at the median."""
    parts = []
    for key, name in measures_:
        rows = [r for r in study.effects(panel, key).values() if r]
        if not rows:
            continue
        high = max(abs(v) for r in rows for v in r) or 1
        w, left = 520, 120
        x, body, points = f.Axis(-high, high, left, w - 140), [], []
        body.append(f'<line class="axis" x1="{x(0):.1f}" x2="{x(0):.1f}" y1="4" y2="88"/>')
        for i, (what, cls) in enumerate((("Effect of A", "rounds"), ("Effect of B", "fission"), ("Interaction", "both"))):
            y, vals = 18 + 28 * i, [r[i] for r in rows]
            body.append(f.text(left - 10, y + 4, what, "label", "end"))
            for v in vals:
                body.append(f'<circle class="dot {cls}" cx="{x(v):.1f}" cy="{y}" r="4.5"/>')
                points.append((x(v), y, None, f"{what}: {v:+,.4g}"))
            m = med(vals)
            body += [f'<line class="mid" x1="{x(m):.1f}" x2="{x(m):.1f}" y1="{y - 10}" y2="{y + 10}"/>',
                     f.text(w - 128, y + 4, f"{'+' if m > 0 else ''}{num(m)} ({sum(v > 0 for v in vals)} up, {sum(v < 0 for v in vals)} down)", "value")]
        body += [f.text(x.a, 106, f"−{num(high)}", "tick", "middle"), f.text(x(0), 106, "0", "tick", "middle"), f.text(x.b, 106, num(high), "tick", "middle")]
        parts.append(f"<figure><figcaption>{esc(name)}</figcaption>{f.svg(w, 112, body, points, name)}</figure>")
    return '<div class="wide">' + "".join(parts) + "</div>"


HOMES = (("bands", "On the move"), ("new_camps", "New camps"), ("known_camps", "Camps come back to"), ("villages", "Villages"))


def home_shares(samples, a, b):
    """Shares of the person-years lived between two sampled years, by home."""
    spent = {k: samples[b][f"mobility.people_years.{k}"] - samples[a][f"mobility.people_years.{k}"] for k, _ in HOMES}
    total = sum(spent.values())
    return {k: v / total for k, v in spent.items()}


# --- What is read -------------------------------------------------------------------------------------

class Panel:
    def __init__(self, stage, seen):
        self.stage = stage
        self.c, self.rows = study.checked(stage, seen)
        self.results = {(r["arm"], r["result"]["seed"]): r["result"] for r in self.rows}
        self.values = study.values_of(self.rows)
        self.arms, self.seeds = list(self.values), sorted(self.values["control"])
        self.samples = {k: screening.flat_samples(r["metrics"]) for k, r in self.results.items()}

    def track(self, arm, fn, seed=None):
        years = sorted(self.samples["control", self.seeds[0]])
        return [(y, med([fn(self.samples[arm, s][y]) for s in ([seed] if seed is not None else self.seeds)])) for y in years]

    def row(self, name, key, unit=""):
        get = key if callable(key) else (lambda arm, s: self.values[arm][s][key])
        return [name, *(spread([get(arm, s) for s in self.seeds], unit) for arm in self.arms)]

    def table(self, rows):
        return f.table(["Median over seeds (range)", *(SAY[a] for a in self.arms)], [self.row(*r) for r in rows], range(1, len(self.arms) + 1))


def share_of_food(kind):
    def fn(s):
        total = sum(s["adoption." + k] for k in SOURCES)
        return s["adoption." + kind] / total if total else None
    return fn


def food_a_head(s):
    return sum(s["adoption." + k] for k in SOURCES) / s["population.total"] if s["year"] else None


def reference(panel):
    """The control's state hashes against Phase 5's control on the same machine and grid."""
    import gradual
    _, old = gradual.checked({"screen": "screen", "pilot": "pilot"}[panel.stage], set())
    before = {r["result"]["seed"]: r["result"]["metrics"] for r in old if r["arm"] == "control"}
    same = total = 0
    for seed in panel.seeds:
        now = panel.results["control", seed]["metrics"]
        same += sum(a == b for a, b in zip(now["state_hashes"], before[seed]["state_hashes"], strict=True))
        total += len(now["state_hashes"])
    if same != total:
        raise ValueError(f"{panel.stage}: the control is not Phase 5's ({same} of {total} hashes)")
    return same


# --- The page -----------------------------------------------------------------------------------------

STYLE = """
:root{color-scheme:light;--bg:#fbfaf7;--card:#fff;--ink:#191919;--soft:#5f5f5f;--line:#dedcd5;--control:#767676;--rounds:#257de0;--fission:#f47230;--both:#00b894;
--land0:#c3c2bb;--land1:#e6e4dd;--after:#257de0;--before:#f47230}
@media(prefers-color-scheme:dark){:root{color-scheme:dark;--bg:#121212;--card:#191919;--ink:#efefef;--soft:#a5a5a5;--line:#333;--control:#9c9c9c;--rounds:#338ced;
--fission:#e76624;--both:#00a888;--land0:#4b4b48;--land1:#2c2c2a;--after:#338ced;--before:#e76624}}
*{box-sizing:border-box}body{font:16px/1.55 system-ui,sans-serif;background:var(--bg);color:var(--ink);margin:auto;max-width:1220px;padding:32px 20px 80px}
h1{font-size:2.3rem;line-height:1.15;max-width:24ch;margin:.2em 0 .5em}h2{font-size:1.5rem;margin:2.6em 0 .4em}h3{font-size:1.08rem;margin:1.8em 0 .4em}
p,li,pre{max-width:80ch}.soft,small{color:var(--soft)}small{display:block;font-weight:400}
.answer{font-size:1.15rem}.scroll{overflow-x:auto;margin:.6rem 0 1.2rem}table{border-collapse:collapse;font-size:.86rem;font-variant-numeric:tabular-nums;width:100%}
th,td{padding:.42rem .6rem;text-align:left;border-bottom:1px solid var(--line);vertical-align:top}th{color:var(--soft);font-weight:600}td:first-child{min-width:7.5em}.n{text-align:right;white-space:nowrap}
.multi{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,330px),1fr));gap:14px}.wide{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,460px),1fr));gap:14px}
.maps{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,270px),1fr));gap:10px;margin-bottom:14px}
figure{margin:0;background:var(--card);border:1px solid var(--line);border-radius:6px;padding:10px 12px}figcaption{font-weight:600;font-size:.92rem}svg{width:100%;display:block}
text{fill:var(--soft);font-size:12px}.label,.value{fill:var(--ink)}.grid{stroke:var(--line)}.axis{stroke:var(--soft)}
.line{fill:none;stroke-width:2;stroke-linejoin:round}.line.control{stroke:var(--control)}.line.rounds{stroke:var(--rounds)}.line.fission{stroke:var(--fission)}.line.both{stroke:var(--both)}
.grain{stroke:var(--card);stroke-width:2}.control{--c:var(--control)}.rounds{--c:var(--rounds)}.fission{--c:var(--fission)}.both{--c:var(--both)}circle.grain,circle.dot{fill:var(--c)}circle.dot{fill-opacity:.65;stroke:var(--card)}
.mid{stroke:var(--ink);stroke-width:2}.land0,.land1{stroke-width:3.2;stroke-linecap:round;fill:none}.land0{stroke:var(--land0)}.land1{stroke:var(--land1)}
circle.before{fill:var(--before)}circle.after{fill:var(--after)}
.legend{display:flex;flex-wrap:wrap;gap:6px 18px;font-size:.88rem;max-width:none}.key{display:inline-block;width:14px;height:4px;border-radius:2px;background:var(--c);margin-right:6px;vertical-align:middle}
.key.dot{width:10px;height:10px;border-radius:50%}.key.bef{--c:var(--before)}.key.aft{--c:var(--after)}
.s1{fill:var(--rounds)}.s2{fill:var(--both)}.s3{fill:var(--fission)}.s4{fill:var(--control)}i.s1{--c:var(--rounds)}i.s2{--c:var(--both)}i.s3{--c:var(--fission)}i.s4{--c:var(--control)}
pre{white-space:pre-wrap;font:.86rem/1.5 ui-monospace,monospace}code{font-size:.9em;overflow-wrap:anywhere}summary{cursor:pointer;font-weight:600;margin:.8em 0}
#tip{position:fixed;pointer-events:none;background:var(--ink);color:var(--bg);font-size:12.5px;padding:4px 8px;border-radius:4px;opacity:0;z-index:9;max-width:260px}
@media print{figure,tr{break-inside:avoid}.scroll{overflow:visible}}
"""

SCRIPT = """
const tip=document.getElementById('tip');
document.querySelectorAll('svg[data-points]').forEach(s=>{const p=JSON.parse(s.dataset.points);
s.addEventListener('pointermove',e=>{const m=s.getScreenCTM().inverse(),x=e.clientX*m.a+m.e,y=e.clientY*m.d+m.f;let b=null,d=324;
for(const q of p){const r=(q[0]-x)**2+(q[1]-y)**2;if(r<d){d=r;b=q}}
if(!b){tip.style.opacity=0;return}tip.textContent=b[3];tip.style.opacity=1;
tip.style.left=Math.min(e.clientX+12,innerWidth-270)+'px';tip.style.top=(e.clientY+14)+'px'});
s.addEventListener('pointerleave',()=>tip.style.opacity=0)});
"""


def verdicts(judged):
    rows = []
    for d in judged:
        m = d["medians"]
        rows.append([SAY[d["arm"]], ("advances" if d["advances"] else "stops") + (f', same as {SAY[d["same_as"]]}' if d["same_as"] else ""),
                     f'{d["signals"]} of 6', f'{m["before_grain"]:+.3g}', f'{m["regions_200"]:+.3g}', f'{m["regions_500"]:+.3g}',
                     f'{m["lasting_500"]:+.3g}', f'{d["healthy"]} of 6', d["collapse"], f'{m["people_ratio"]:.2f}',
                     "yes" if d["transfers"] else "no", "yes" if d["phase5_veto"] else "no"])
    return f.table(["Arm", "Outcome", "Seeds with the signal", "Regions before grain", "Regions by 200", "Regions by 500", "Lasting regions", "Healthy seeds",
                    "Collapses, both panels", "People, × control", "Pilot agrees", "Phase 5's veto"], rows, range(2, 12))


def pair_table(p):
    rows = []
    for seed in p.seeds:
        for arm in p.arms:
            v = p.values[arm][seed]
            d = study.paired(v, p.values["control"][seed])
            rows.append([seed, SAY[arm], "not by 500" if v["grain_year"] is None else v["grain_year"], v["before_grain"],
                         *(v[f"regions_{y}"] for y in study.YEARS), v["lasting_500"], num(v["people_500"]),
                         *(("–",) * 3 if arm == "control" else ("yes" if d["signal"] else "no", f'{d["people_ratio"]:.2f}',
                                                                ", ".join(d["unhealthy"] + ["slower growth"] * d["slower"]) or "none"))])
    return f.table(["Seed", "Arm", "Grain year", "Regions before grain", *(f"By {y}" for y in study.YEARS), "Lasting", "People", "Signal",
                    "People, × control", "Flags"], rows, range(2, 13))


def spread_section(p):
    regions = lambda s: s["expansion.inhabited.regions_ever"]
    many = len(p.seeds) > 8
    out = [f'<h2 id="{p.stage}">{PANEL[p.stage]}</h2>', "<h3>Land lived in, seed by seed</h3>",
           '<p class="soft">Regions (about 220 km across) ever lived in. The dot marks the year half of local food is grain; a line without a dot had not got there by year 500.</p>',
           legend(), '<div class="multi">']
    if many:
        out.append(chart({a: p.track(a, regions) for a in p.arms}, "Median of the seeds"))
    else:
        out += [chart({a: p.track(a, regions, s) for a in p.arms}, f"Seed {s}", marks={a: p.values[a][s]["grain_year"] for a in p.arms}) for s in p.seeds]
    out += ["</div>", "<details><summary>Every seed and arm, as numbers</summary>" + pair_table(p) + "</details>",
            "<h3>Kinds of spread</h3>", p.table([
                ("Regions first lived in before grain", "before_grain"),
                *((f"Regions ever lived in, year {y}", f"regions_{y}") for y in study.YEARS),
                *((f"Landmasses ever lived on, year {y}", f"continents_{y}") for y in (50, 200, 500)),
                ("Fixed reach from the homeland, lived in by 500", "fixed_500"), ("Reach opened by settled footholds, year 500", "opened_500"),
                ("Lived in now, year 500", "now_500"), ("Held for the last 20 years, year 500", "held_500"),
                ("Lasting (20 years unbroken)", "lasting_500"), ("Recurring (3 or more arrivals)", "recurring_500"), ("Passing", "passing_500"), ("Seen only between two yearly looks", "regions_between")])]
    return "".join(out)


def life_section(p):
    out = ["<h3>How people lived</h3>", '<p class="soft">Medians of the seeds at each sample.</p>', legend(), '<div class="multi">',
           chart({a: p.track(a, lambda s: s["population.total"]) for a in p.arms}, "People (log scale)", log=True),
           chart({a: p.track(a, screening.TRACKS["mobile"][2]) for a in p.arms}, "People in bands and camps", "share", high=1),
           chart({a: p.track(a, share_of_food("grain")) for a in p.arms}, "Grain in local food", "share", high=1),
           chart({a: p.track(a, share_of_food("wild")) for a in p.arms}, "Wild food in local food", "share", high=1),
           chart({a: p.track(a, food_a_head) for a in p.arms}, "Food produced a head, years of need"),
           chart({a: p.track(a, lambda s: s["health.hunger.people_share"]) for a in p.arms}, "Hungry people", "share"),
           "</div><h3>Time spent mobile, in camps and in villages</h3>",
           '<p class="legend">' + "".join(f'<span><i class="key s{i + 1}"></i>{n}</span>' for i, (_, n) in enumerate(HOMES)) + "</p>"]
    spans = ((0, 25), (25, 50), (50, 100), (100, 200), (200, 500))
    rows = [(f"{a}–{b}, {SAY[arm]}", {k: med([home_shares(p.samples[arm, s], a, b)[k] for s in p.seeds]) for k, _ in HOMES})
            for a, b in spans for arm in p.arms]
    rows = [(n, {k: v / sum(d.values()) for k, v in d.items()}) for n, d in rows]
    parts = [(k, n, f"s{i + 1}") for i, (k, n) in enumerate(HOMES)]
    out += [f"<figure>{f.stack(rows, parts, left=170, row_h=26)}</figure>",
            '<p class="soft">Shares of person-years between two years. Medians of the seeds, scaled to add to one.</p>',
            "<h3>People, food and health</h3>", p.table([
                *((f"People, year {y}", f"people_{y}") for y in study.YEARS), ("Births so far, net of ordinary deaths", "births"),
                ("Deaths so far, of hunger, sickness and storms", lambda a, s: p.samples[a, s][500]["health.deaths"]),
                ("Hungry share, mean from year 100", "hunger", "share"), ("Worst single year's loss", "worst_fall", "share"),
                ("Food produced a head, year 500", "food_head"),
                *((f"{k.title()} in local food, year 500", lambda a, s, k=k: share_of_food(k)(p.samples[a, s][500]), "share") for k in SOURCES),
                ("First year a tenth of food is grain", "tenth_grain_year"), ("First year half of it is", "grain_year"), ("Half of groups labelled farming", "half_farm")]),
            "<h3>Settlements, cultures and tools</h3>", p.table([
                ("Settled places, year 500", "villages_500"), ("Median place", "size_median_500"), ("Share of everyone in the largest", "largest_share_500", "share"),
                ("Peoples, year 500", "peoples_500"), ("How unlike they are", "unlike_500", "share"), ("Farthest group from home, km", "farthest_500"),
                ("Practices in use, year 500", lambda a, s: p.samples[a, s][500]["technology.practices"]),
                ("Processor seconds", "cpu_s"), ("Peak memory, MB", "memory_mb")])]
    return "".join(out)


def decisions_section(p):
    def looks(arm, group, key):
        return sum(p.samples[arm, s][500][f"mobility.{group}.{key}"] for s in p.seeds)

    def grid(group, names, arms, what):
        rows = []
        for key, name in names.items():
            counts = [looks(a, group, key) for a in arms]
            totals = [sum(looks(a, group, k) for k in names) for a in arms]
            rows.append([name, *(f"{c:,} ({num(c / t, 'share')})" if t else "–" for c, t in zip(counts, totals))])
        return f.table([what, *(SAY[a] for a in arms)], rows, range(1, len(arms) + 1))
    partings = [a for a in p.arms if a in ("fission", "both")]
    trips = {a: [x for s in p.seeds for x in p.results[a, s]["metrics"]["journeys"]["foundings"]] for a in p.arms}
    out = ["<h3>Why people settled, moved and parted</h3>", '<p class="soft">Totals over the seeds, to year 500.</p>',
           grid("settled", CHOICE, p.arms, "Villages built, by what weighing the year said"),
           "<p class=\"soft\">Without rounds the engine builds whatever the weighing says; it is only counted there.</p>",
           grid("weighed", CHOICE, p.arms, "Camps' yearly looks")]
    if partings:
        out.append(grid("parted", PARTED, partings, "Bands' and camps' yearly looks for a second home"))
        out.append(f.table(["Daughter bands", *(SAY[a] for a in partings)], [
            [name, *(f"{looks(a, 'daughters', k):,}" for a in partings)] for k, name in
            (("sent", "Sent out"), ("alive", "With people left at year 500"), ("settled", "In a village at year 500"), ("over_water", "Reached another landmass on foot"),
             ("water_in_the_way", "Looks where only water lay between them and good land"))], range(1, 3)))
    out.append(f.table(["All new places", *(SAY[a] for a in p.arms)], [
        ["Founded, villages' daughters included", *(f'{sum(p.results[a, s]["metrics"]["journeys"]["founded"] for s in p.seeds):,}' for a in p.arms)],
        ["Founded by a mobile group", *(f"{sum(x[1] for x in trips[a]):,}" for a in p.arms)],
        ["Distance, km, median (range)", *(spread([x[6] for x in trips[a]]) for a in p.arms)],
        ["Distance, founded by a mobile group", *(spread([x[6] for x in trips[a] if x[1]]) for a in p.arms)],
        ["Moves of bands and camps", *(f"{looks(a, 'moves', 'all'):,}" for a in p.arms)],
        ["of them to a known camp or cache", *(f"{looks(a, 'moves', 'returns'):,}" for a in p.arms)]], range(1, len(p.arms) + 1)))
    return "".join(out)


def maps_section(p):
    out = ["<h3>The same worlds, four ways</h3>",
           '<p class="legend"><span><i class="key dot bef"></i>First lived in before half of food was grain</span><span><i class="key dot aft"></i>After</span></p>',
           '<p class="soft">Each pale dot is a region people could live in; the darker ones can be reached from the homeland by straits of up to 100 km.</p>']
    for s in p.seeds:
        out.append('<div class="maps">' + "".join(world_map(p.results[a, s], p.values[a][s], f"Seed {s}, {SAY[a]}") for a in p.arms) + "</div>")
    return "".join(out)


def provenance(panels, matched):
    rows, units, clocks = [], [], {}
    for p in panels:
        worker, level, _ = study.PANELS[p.stage]
        log = Path(study.station(p.stage).folder(p.c["campaign_id"])) / "log.jsonl"
        sent = [e for e in map(json.loads, log.read_text(encoding="utf8").splitlines()) if e["event"] == "dispatch"][-1]
        clocks[p.stage] = sent["start"], sent["end"]
        res = [r["result"]["resources"] for r in p.rows]
        rows.append([p.c["campaign_id"], worker, level, len(p.rows), f'{sum(r["result"]["progress_years"] for r in p.rows):,}',
                     f'{sent["end"] - sent["start"]:.0f}', f'{sum(r["cpu_s"] for r in res):.0f}', f'{max(r["peak_memory_mb"] for r in res):.0f}',
                     num(max((r["max_temperature_c"] or 0 for r in res))) if worker == "tachi" else "not guarded",
                     matched.get(p.stage, "–"), Raw(f"<code>{protocol.digest(p.c)}</code>")])
        for row in p.rows:
            r = row["result"]
            units.append([r["work_unit_id"], r["duration_s"], r["resources"]["cpu_s"], r["resources"]["max_temperature_c"],
                          Raw(f'<code>{r["metrics"]["state_hash"]}</code>'), Raw(f'<code>{r["checksum"]}</code>')])
    builds = [[b["platform"], b["compiler"], Raw(f'<code>{b["files"]["societas_research"]}</code>'), b["source"]]
              for b in {p.c["build"]["platform"]: p.c["build"] for p in panels}.values()]
    order = ("Laconia ran the pilot while the matching Linux worker was still being built, before Tachi's guarded repeat and screen."
             if clocks["pilot"][1] <= clocks["screen"][0] else "The pilot and the screen overlapped.")
    return (f"<p>Every run reached year 500. {order} The two machines differ in "
            "compiler, system and, for the pilot, resolution, so a difference between them has no single cause.</p>"
            + f.table(["Campaign", "Worker", "Level", "Runs", "World-years", "Elapsed s", "Processor s", "Peak MB", "Hottest °C",
                       "Control hashes equal to Phase 5's", "Manifest SHA-256"], rows, range(2, 10))
            + f"<p>Runner commit <code>{study.BUILD}</code>.</p>" + f.table(["Platform", "Compiler", "Runner SHA-256", "Built by"], builds)
            + "<details><summary>Every work unit and its checksum</summary>"
            + f.table(["Work unit", "Wall s", "Processor s", "°C", "State", "Result SHA-256"], units, range(1, 4)) + "</details>")


def section(doc, name):
    return doc.split(f"## {name}\n")[1].split("\n## ")[0].strip()


def markdown(text):
    """The little Markdown the sprint page uses: paragraphs, lists, tables, bold and code."""
    import re
    line = lambda s: re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", re.sub(r"\*\*(.+?)\*\*|(?<!\*)\*([^*]+)\*", lambda m: f"<b>{m[1]}</b>" if m[1] else f"<i>{m[2]}</i>",
                                                                       re.sub(r"`([^`]+)`", r"<code>\1</code>", esc(s))))
    out = []
    for block in text.split("\n\n"):
        rows = block.strip().split("\n")
        if rows[0].startswith("### "):
            out.append(f"<h3>{line(rows.pop(0)[4:])}</h3>")
        if not rows:
            continue
        if rows[0].startswith("|"):
            cells = [[Raw(line(c.strip())) for c in r.strip("|").split("|")] for r in rows]
            out.append(f.table([re.sub("<.*?>", "", c) for c in cells[0]], cells[2:]))
        elif rows[0].startswith("- "):
            out.append("<ul>" + "".join(f"<li>{line(r[2:])}</li>" for r in rows) + "</ul>")
        else:
            out.append(f"<p>{line(' '.join(rows))}</p>")
    return "".join(out)


EFFECTS = (("before_grain", "Regions before grain"), ("regions_100", "Regions by year 100"), ("regions_200", "Regions by year 200"),
           ("regions_500", "Regions by year 500"), ("lasting_500", "Lasting regions by year 500"), ("grain_year", "Grain year, where all four arms have one"),
           ("mobile_200", "Share of people mobile, year 200"), ("people_500", "People, year 500"))


def render(panels, judged, matched, doc):
    by = {p.stage: p for p in panels}
    page = ['<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">',
            f"<title>Societas: Before the Village</title><style>{STYLE}</style></head><body><p class=\"soft\">Societas research station, Phase 6</p>",
            "<h1>Do early villages keep peoples close to home?</h1>", f'<div class="answer">{markdown(section(doc, "Findings"))}</div>',
            "<h2>Against the rules declared before the runs</h2>", verdicts(judged),
            '<p class="soft">Differences are medians over the six screen seeds, each against its own control. '
            "The signal needs 5 more regions before grain, twice the control's, and 2 more by year 200. "
            "“Phase 5's veto” says whether a seed ended under a quarter of its control's people, which stopped an arm in Phase 5 and is only reported here.</p>"]
    if len(panels) > 2:
        page += ["<h3>On the other familiar seeds</h3>", f.table(
            ["Panel", "Arm", "Seeds with the signal", "Regions before grain", "By 200", "By 500", "Lasting", "Healthy", "People, × control", "Holds"],
            [[PANEL[p.stage], SAY[a], f'{sum(d["signal"] for d in ds)} of {len(ds)}',
              *(f'{med([d[k] for d in ds]):+.3g}' for k in ("before_grain", "regions_200", "regions_500", "lasting_500")),
              f'{sum(not d["unhealthy"] for d in ds)} of {len(ds)}', f'{med([d["people_ratio"] for d in ds]):.2f}', "yes" if study.holds(p.values, a) else "no"]
             for p in panels[2:] for a in p.arms[1:] for ds in [list(study.pairs_of(p.values, a).values())]], range(2, 10))]
    page += ["<h2>What each rule did, apart and together</h2>",
             '<p class="soft">A dot is a seed: the rule\'s effect averaged over the other rule off and on. At the right, the median and how many seeds rose and fell. '
             "An interaction above 0 means the two together do more than their sum.</p>"]
    for stage in ("screen", "pilot"):
        page += [f"<h3>{PANEL[stage]}</h3>", effect_dots(by[stage].values, EFFECTS)]
    for p in panels:
        page += [spread_section(p), life_section(p), decisions_section(p), maps_section(p) if len(p.seeds) <= 8 else ""]
    page += ["<h2>The rules and their numbers</h2>", markdown(section(doc, "The two rules")),
             f.table(["Arm", "rounds", "fission", "plots", "sow_people", "split_crowding"],
                     [[SAY[a], *study.ARMS[a], 0, 1.45, 1.0] for a in ARMS], range(1, 6)),
             "<details><summary>Every balance number of the simulation at this commit</summary>",
             f.table(["Parameter", "Value", "Unit", "What it affects", "Source"],
                     [[q["name"], q["value"], q["unit"], q["affects"], f'{q["file"]}:{q["line"]}'] for q in parameters.inventory(study.BUILD, study.HERE.parents[1])]),
             "</details><h2>Evidence</h2>", provenance(panels, matched), "<h3>To run it again</h3>", f"<pre>{esc(section(doc, 'Reproduction'))}</pre>",
             f"<details><summary>The declaration, as sealed in every manifest</summary><pre>{esc(panels[0].c['predeclared']['criteria'])}</pre></details>",
             f'<div id="tip"></div><script>{SCRIPT}</script></body></html>']
    return "".join(page)


def main():
    seen = set()
    guard = study.checked("guard", seen)
    panels = [Panel(s, seen) for s in ("screen", "pilot")]
    for stage in study.LATER:
        if (Path(study.station(stage).folder("village-" + stage)) / "seal.json").is_file():
            panels.append(Panel(stage, seen))
    if guard[1][0]["result"]["metrics"] != panels[0].results["control", 1]["metrics"]:
        raise ValueError("the guarded repeat differs from the screen's control")
    matched = {p.stage: reference(p) for p in panels[:2]}
    judged = study.judge({p.stage: p.values for p in panels[:2]})
    pairs = [dict(panel=p.stage, seed=s, arm=a, **{"d_" + k if k in p.values[a][s] else k: v for k, v in study.paired(p.values[a][s], p.values["control"][s]).items()},
                  **p.values[a][s]) for p in panels for s in p.seeds for a in p.arms]
    for row in pairs:
        row["unhealthy"] = " ".join(row["unhealthy"])
    with (study.ROOT / "paired.csv").open("w", encoding="utf8", newline="") as fp:
        out = csv.DictWriter(fp, fieldnames=list(pairs[0]))
        out.writeheader()
        out.writerows(pairs)
    protocol.write_atomic(str(study.ROOT / "results.json"), dict(
        runner=study.BUILD, judged=judged, control_hashes_equal_to_phase5=matched,
        holds={p.stage: {a: study.holds(p.values, a) for a in p.arms[1:]} for p in panels[2:]},
        effects={p.stage: {k: study.effects(p.values, k) for k, _ in EFFECTS} for p in panels[:2]}, runs=pairs))
    doc = (study.HERE.parents[1] / "docs/sprints/before-the-village.md").read_text(encoding="utf8")
    (study.ROOT / "report.html").write_text(render(panels, judged, matched, doc), encoding="utf8", newline="\n")
    print(json.dumps(judged, indent=1))


if __name__ == "__main__":
    main()

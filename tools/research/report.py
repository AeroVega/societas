#!/usr/bin/env python3
"""A campaign's report: one HTML file that needs nothing else, and its exports (docs/research-station.md).

    report.py <campaign id> --findings <findings.json> [--out folder]

Every number on the page is worked out here from results whose checksums were checked again first. The words of
the findings are written by a person or an agent; the numbers inside them are looked up, as
{{arm | figure @ year | median share}}, so that they cannot drift from the evidence. It recommends nothing.
"""
import argparse
import copy
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import campaign
import figures as f
import measures
import parameters
import protocol
import research
from figures import Raw, esc, num

YEARS = (50, 200, 500, 1000, 1800)
REACHABLE = ("home", "strait")
BROKEN_IN = {  # where in the chain each break is
    "in reach": ("no_bed",), "arriving": ("no_shipment", "buried", "unfound", "spent", "undug"), "enough": ("trickle",),
    "known": ("no_knowledge",), "worth it": ("against_land", "against_material", "against_accord", "against_hands", "against_rests"),
}
STAGES = {"in reach": "A bed in reach, or a trading partner who digs", "arriving": "And some is dug or sent",
          "enough": "And enough for a smith to work", "known": "And the craft is known", "worth it": "And it is in use"}
CALLED = {  # milestones by a name that stands alone on a chart
    "strait_crossing": "Settled over up to 100 km of water", "near_crossing": "Settled over 100 to 320 km of water", "ocean_crossing": "Settled over more than 320 km",
    "regions_10": "A tenth of the regions in reach lived in", "regions_25": "A quarter of the regions in reach", "regions_50": "Half of the regions in reach",
    "regions_75": "Three quarters of the regions", "elders": "Ruled by councils of elders", "chiefs": "Ruled by a chief", "league": "Ruled by a league",
    "half_farm": "Half of all people farm", "half_settled": "Half of all people are settled",
}
FOOD = {"fed": "Fed all year", "drought": "Hungry: drought", "flood": "Hungry: flood", "cold": "Hungry: cold", "too_many_for_the_land": "Hungry: too many for the land",
        "other": "Hungry: another reason"}
WHY_IDLE = {"material": "nothing to work reaches them", "fuel": "no fuel", "hands": "no hands to spare", "demand": "nobody wants more", "upkeep": "not mended", "water": "no water"}
LIVES = (("band", "Mobile bands", "c1"), ("camp", "Seasonal camps", "c2"), ("still", "Settled, not farming", "c3"), ("farm", "Settled, farming", "c4"))


# --- The evidence -------------------------------------------------------------------------------------

class World:
    def __init__(self, seed, unit, state, result):
        self.seed, self.unit, self.state, self.result = seed, unit, state, result
        metrics = (result or {}).get("metrics")
        self.history = metrics["history"] if metrics else None
        self.samples = {s["year"]: dict(measures.flat(s)) for s in metrics["samples"]} if metrics else {}
        self.watched = result["progress_years"] if metrics else -1

    def figure(self, spec, year):
        """The sum of some paths, over the sum of others if there are any. None if there is no such year or value."""
        sample = self.samples.get(year)
        if sample is None:
            return None

        def total(paths):
            values = [sample.get(p, 0 if re.search(r"\.(stops|people|idle|not_used_because)\.", p) else None) for p in paths]
            return None if any(v is None for v in values) else sum(values)
        top = total(spec["figure"])
        if "over" not in spec:
            return top
        under = total(spec["over"])
        return top / under if top is not None and under else None

    def lived_by(self, year):
        """The share of the regions at home and over straits that had been lived in by a year."""
        regions = [r for r in self.history["regions"] if r[2] in (0, 1) and r[3]]
        return sum(1 for r in regions if r[4] is not None and r[4] <= year) / len(regions) if regions else None


class Arm:
    def __init__(self, c, arm, rows):
        self.name, self.purpose, self.grid, self.horizon = arm["name"], arm["purpose"], arm["grid_level"], arm["horizon_years"]
        self.every = arm["sample_every_years"]
        self.worlds = [World(r["unit"]["seed"], r["unit"], r["state"], r["result"]) for r in rows if r["arm"] == arm["name"]]
        self.measured = [w for w in self.worlds if w.samples]
        self.common = min((w.watched for w in self.measured), default=0)

    @property
    def km(self):
        return {5: 224, 6: 112, 7: 56, 8: 28}[self.grid]

    def only(self, seeds):
        """The same arm with some of its worlds."""
        arm = copy.copy(self)
        arm.worlds, arm.measured = ([w for w in ws if w.seed in seeds] for ws in (self.worlds, self.measured))
        return arm

    def at(self, spec, year):
        """{seed: value} of a figure over the worlds measured at a year."""
        out = {w.seed: w.figure(spec, year) for w in self.measured}
        return {s: v for s, v in out.items() if v is not None}

    def times(self, milestone):
        """[(seed, year reached or None, year watched to)]"""
        return [(w.seed, w.history["milestones"][milestone], w.watched) for w in self.measured]

    def line(self, spec):
        return {w.seed: [(y, w.figure(spec, y)) for y in w.samples] for w in self.measured}

    def last_shared(self, share=0.8):
        """The last of the report's years that at least this share of the worlds was measured at."""
        return max((y for y in YEARS if self.worlds and sum(y in w.samples for w in self.worlds) >= share * len(self.worlds)), default=0)


class Evidence:
    def __init__(self, station, campaign_id):
        self.station, self.c = station, station.campaign(campaign_id)
        self.counts, self.wrong = station.verify(self.c)
        self.rows = station.rows(self.c)
        self.arms = {a["name"]: Arm(self.c, a, self.rows) for a in self.c["arms"]}

    def judge(self, target):
        """A proposed target against the worlds: what was seen, and nothing about whether it is good."""
        arm, m = self.arms[target["arm"]], target["measure"]
        year = m.get("year") or m.get("by")
        if "where" in m:  # only the worlds where the question can be asked, by a figure of at least 1
            asked = arm.at(m["where"], m["where"]["year"])
            arm = arm.only({s for s, v in asked.items() if v >= 1})
        out = {"n": 0, "of": len(arm.worlds), "median": None, "q1": None, "q3": None, "min": None, "max": None, "interval": None,
               "inside": None, "values": {}}
        if "worlds" in m:
            # A world cut short after it got there could only ever count as a yes, so those cut short are left out.
            watched = [t for _, t, w in arm.times(m["worlds"]) if w >= m["by"]]
            if watched:
                hits = sum(t is not None and t <= m["by"] for t in watched)
                out.update(n=len(watched), median=hits / len(watched), interval=f.share_interval(hits, len(watched)))
        else:
            if "figure" in m:
                values = arm.at(m, year)
            elif "regions_at" in m:
                values = {w.seed: w.lived_by(w.history["milestones"][m["regions_at"]]) for w in arm.measured
                          if w.history["milestones"][m["regions_at"]] is not None}
                values = {s: v for s, v in values.items() if v is not None}
            else:
                values = {s: t for s, t, _ in arm.times(m["milestone"]) if t is not None}
                times = [(t, w) for _, t, w in arm.times(m["milestone"])]
                out["reached"] = f.reached_by(times)
            v = list(values.values())
            out.update(n=len(v), values=values)
            if v:
                out.update(median=f.median(v), q1=f.quantile(v, .25), q3=f.quantile(v, .75), min=min(v), max=max(v), interval=f.median_interval(v),
                           inside=sum(self.within(target, x) for x in v))
            if "milestone" in m:  # worlds that had not got there when the watch ended are part of the answer
                out.update(n=len(arm.measured), q1=out["reached"][0], median=out["reached"][1], q3=out["reached"][2], interval=None,
                           got_there=len(v))
        mid = out["median"]
        out["says"] = ("not measured" if not out["n"] else "not reached by half" if mid is None else
                       "inside" if self.within(target, mid) else "below" if target["low"] is not None and mid < target["low"] else "above")
        return out

    @staticmethod
    def within(target, v):
        return (target["low"] is None or v >= target["low"]) and (target["high"] is None or v <= target["high"])

    # Numbers inside the findings' words

    def look_up(self, words):
        parts = [p.strip() for p in words.split("|")]
        if len(parts) != 3 or parts[0] not in self.arms:
            raise protocol.Invalid(f"a finding asks for {words!r}")
        arm, (what, *unit) = self.arms[parts[0]], parts[2].split()
        unit = unit[0] if unit else ""
        if parts[1].startswith("milestone:"):
            times = arm.times(parts[1][10:])
            got = [t for _, t, _ in times if t is not None]
            if what == "count":
                return f"{len(got)} of {len(times)}"
            values, value = got, f.reached_by([(t, w) for _, t, w in times])[1] if what == "median" else None
            if what == "median":
                return num(value) if value is not None else "not reached by half"
        else:
            spec, year = parts[1].rsplit("@", 1)
            top, *under = spec.split("/")
            spec = {"figure": [p.strip() for p in top.split("+")], **({"over": [p.strip() for p in under[0].split("+")]} if under else {})}
            for path in [*spec["figure"], *spec.get("over", ())]:
                if measures.definition(path) is None:
                    raise protocol.Invalid(f"a finding names {path}, which is not a figure")
            values = list(arm.at(spec, arm.common if year.strip() == "common" else int(year)).values())
        if what == "n":
            return str(len(values))
        if what == "nonzero":
            return f"{sum(1 for v in values if v)} of {len(values)}"
        if not values:
            raise protocol.Invalid(f"nothing was measured for {words!r}")
        if what == "range":
            return f"{num(min(values), unit)} to {num(max(values), unit)}"
        return num({"median": f.median, "min": min, "max": max, "q1": lambda v: f.quantile(v, .25), "q3": lambda v: f.quantile(v, .75)}[what](values), unit)

    def fill(self, words):
        """Words to HTML, with their numbers looked up, `code` and **weight**."""
        words = re.sub(r"\{\{(.+?)\}\}", lambda m: self.look_up(m[1]), words)
        words = re.sub(r"`(.+?)`", r"<code>\1</code>", esc(words))
        return Raw(re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", words))


def mean(values):
    values = list(values)
    return sum(values) / len(values) if values else 0.0


# --- The page -----------------------------------------------------------------------------------------

def figure(title, says, body, table="", note=""):
    return (f'<figure><figcaption><b>{esc(title)}</b><span>{says}</span></figcaption>{body}'
            + (f'<p class="note">{note}</p>' if note else "") + (f"<details><summary>Table</summary>{table}</details>" if table else "") + "</figure>")


def by_year(arm, spec, unit):
    """The table behind a line chart."""
    years = [y for y in YEARS if any(y in w.samples for w in arm.measured)]
    years = sorted({*years, arm.common})
    rows = [[w.seed, *(num(w.figure(spec, y), unit) if y in w.samples else "not measured" for y in years), w.watched] for w in arm.measured]
    return f.table(["World", *(f"Year {y:,}" for y in years), "Measured to"], rows, range(1, len(years) + 2))


def trajectories(ev, title, says, spec, unit="", log=False, high=None, marks=(), arms=("full", "screen")):
    """The same figure for each arm side by side, never on one drawing: they are different worlds."""
    out = []
    for name in arms:
        arm = ev.arms[name]
        out.append(f'<div><h4>{esc(LABEL[name].format(km=arm.km))}</h4>{f.lines(arm.line(spec), unit, log, high, marks=marks)}</div>')
    tables = "".join(f"<h4>{esc(LABEL[n].format(km=ev.arms[n].km))}</h4>" + by_year(ev.arms[n], spec, unit) for n in arms)
    return figure(title, says, f'<div class="pair">{"".join(out)}</div>', tables)


LABEL = {"full": "Full resolution, {km} km cells", "screen": "Coarse screen, {km} km cells", "bridge": "Middle resolution, {km} km cells", "again": "Repeat of two worlds, {km} km cells"}


def coverage(ev):
    rows, out = [], []
    for arm in ev.arms.values():
        states = {}
        for w in arm.worlds:
            name = w.state["state"] if w.state else "not run"
            states[name] = states.get(name, 0) + 1
        reached = [w.watched for w in arm.measured]
        res = [w.result["resources"] for w in arm.measured]
        rows.append([arm.name, Raw(esc(arm.purpose)), f"{arm.km} km", len(arm.worlds), arm.horizon, ", ".join(f"{n} {s}" for s, n in sorted(states.items())),
                     f"{min(reached)}–{max(reached)}, median {f.median(reached):.0f}" if reached else "–",
                     f"{max(w.result['duration_s'] for w in arm.measured):.0f} s" if reached else "–",
                     f"{max(r['peak_memory_mb'] for r in res):.0f} MB" if reached else "–",
                     f"{max(r['max_temperature_c'] or 0 for r in res):.0f} °C" if reached else "–"])
    out.append(f.table(["Set", "What for", "Cells", "Worlds", "Asked for, years", "Outcome", "Measured to, year", "Longest job", "Most memory", "Hottest"],
                       rows, (3, 4)))
    return "".join(out)


def survived(ev):
    """How many worlds are still measured at each of the report's years."""
    rows = [[f"{LABEL.get(a.name, a.name).format(km=a.km)}", *(f"{sum(y in w.samples for w in a.worlds)} of {len(a.worlds)}" for y in YEARS)]
            for a in ev.arms.values()]
    return f.table(["Set", *(f"Year {y:,}" for y in YEARS)], rows, range(1, 6))


def scorecard(ev):
    out, group = [], None
    say = {"inside": ("good", "✓", "median inside"), "below": ("warn", "↓", "median below"), "above": ("warn", "↑", "median above"),
           "not reached by half": ("warn", "…", "not reached by half the worlds"), "not measured": ("none", "–", "not measured")}
    head = ("<div class=\"scroll\"><table class=\"score\"><thead><tr><th>Proposed outcome</th><th>Proposed range</th><th class=\"n\">Median</th>"
            "<th class=\"n\">Middle half</th><th class=\"n\">Range</th><th class=\"n\">Worlds</th><th class=\"n\">Uncertainty</th><th>Seen against proposed</th></tr></thead><tbody>")
    for t in ev.c["targets"]:
        r, u = ev.judge(t), t["unit"]
        if t["group"] != group:
            group = t["group"]
            out.append(f'<tr class="group"><th colspan="8">{esc(group)}</th></tr>')
        low, high = t["low"], t["high"]
        asked = f"{num(low, u)} to {num(high, u)}" if None not in (low, high) else f"{num(low, u)} or more" if high is None else f"{num(high, u)} or less"
        asked += "" if u.startswith("share") else f" {u}"
        worlds = "worlds" in t["measure"]
        cls, mark, words = say[r["says"]]
        if worlds:
            words = words.replace("median", "share")
            spread = whole = "–"
        else:
            spread = "–" if r["q1"] is None and r["q3"] is None else f"{num(r['q1'], u)} – {num(r['q3'], u) if r['q3'] is not None else 'not reached'}"
            whole = "–" if r["min"] is None else f"{num(r['min'], u)} – {num(r['max'], u)}"
        n = f"{r['n']} of {r['of']}"
        if r.get("got_there") is not None:
            n = f"{r['got_there']} of {r['n']} got there"
        inside = f"; {r['inside']} of {len(r['values'])} worlds inside" if r["inside"] is not None else ""
        interval = "–" if not r["interval"] else f"{num(r['interval'][0], u)} – {num(r['interval'][1], u)}"
        out.append(f'<tr><td><b>{esc(t["says"])}</b><small>{esc(t["how"])} · {esc(LABEL[t["arm"]].format(km=ev.arms[t["arm"]].km))}</small></td>'
                   f'<td>{esc(asked)}</td><td class="n">{num(r["median"], u)}</td><td class="n">{spread}</td><td class="n">{whole}</td>'
                   f'<td class="n">{n}</td><td class="n">{interval}</td><td><span class="chip {cls}">{mark} {esc(words)}</span><small>{esc(inside.lstrip("; "))}</small></td></tr>')
    return head + "".join(out) + "</tbody></table></div>"


def lifeways(ev, name):
    arm, parts = ev.arms[name], LIVES
    ways = ("foraging", "farming", "herding")
    spec = {"band": [f"subsistence.band.{w}.people" for w in ways], "camp": [f"subsistence.camp.{w}.people" for w in ways],
            "still": ["subsistence.village.foraging.people", "subsistence.village.herding.people"], "farm": ["subsistence.village.farming.people"]}
    years = [y for y in (0, 50, 100, 150, 200, 300, 400, 500, 750, 1000) if y <= arm.common]
    years = sorted({*years, arm.common})
    rows, table = [], []
    for y in years:
        shares = {k: arm.at({"figure": p, "over": ["population.total"]}, y) for k, p in spec.items()}
        average = {k: mean(v.values()) for k, v in shares.items()}
        rows.append((f"Year {y:,}", average))
        table.append([y, len(shares["farm"]), *(f"{num(f.median(list(v.values())), 'share')} ({num(min(v.values(), default=None), 'share')}–{num(max(v.values(), default=None), 'share')})" for v in shares.values())])
    return (f.legend(parts) + f.stack(rows, parts),
            f.table(["Year", "Worlds", *(f"{p[1]}: median (range)" for p in parts)], table, (0, 1)))


def milestones(ev, name):
    arm = ev.arms[name]
    end = max(w.watched for w in arm.measured)
    rows, table, never = [], [], []
    for m, words in measures.MILESTONES.items():
        words = CALLED.get(m, words)
        times = arm.times(m)
        got = {s: t for s, t, _ in times if t is not None}
        if not got:
            never.append(words)
            table.append([words, f"0 of {len(times)}", "–", "–", "–"])
            continue
        q = f.reached_by([(t, w) for _, t, w in times])
        rows.append((words, got, f"{len(got)} of {len(times)} worlds", (q[0], q[2]) if q[0] is not None and q[2] is not None else None, q[1]))
        table.append([words, f"{len(got)} of {len(times)}", *(num(x) if x is not None else "later than watched" for x in q)])
    rows.sort(key=lambda r: (r[4] if r[4] is not None else 9e9, min(r[1].values())))
    note = f"No world got there while it was watched: {esc('; '.join(w[0].lower() + w[1:] for w in never))}." if never else ""
    return f.strip(rows, end), f.table(["Milestone", "Worlds", "A quarter by", "Half by", "Three quarters by"], table, (1, 2, 3, 4)), note


def knowledge(ev, name):
    """Each practice from first known to first used, and how it came and went."""
    arm = ev.arms[name]
    rows, table, never = [], [], []
    n = len(arm.measured)
    for p in arm.measured[0].history["practices"] if arm.measured else ():
        of = [(w.history["practices"][p], w.watched) for w in arm.measured if p in w.history["practices"]]
        known, used = (f.reached_by([(h[k], w) for h, w in of])[1] for k in ("known", "used"))
        count = {k: sum(h[k] is not None for h, _ in of) for k in ("known", "used", "tenth", "half")}
        if not count["known"]:
            never.append(p)
            continue
        got = [num(mean(h[k] for h, _ in of)) for k in ("worked_out", "learned", "carried", "refused", "lapsed", "lost")]
        rows.append((p[0].upper() + p[1:], known, used, f"{count['known']} know, {count['used']} use"))
        table.append([p, *(f"{count[k]} of {n}" for k in ("known", "used", "tenth", "half")), num(known), num(used), *got])
    late = 1e9
    order = sorted(range(len(rows)), key=lambda i: (rows[i][1] or late, rows[i][2] or late, -int(rows[i][3].split()[0]), rows[i][0]))
    end = max((w.watched for w in arm.measured), default=1)
    return (f.spans([rows[i] for i in order], end),
            f.table(["Practice", "Worlds know it", "Use it", "In a tenth of places", "In half", "Known by half, year", "Used by half, year", "Worked out", "Learned", "Carried",
                     "Refused", "Lapsed", "Forgotten"], [table[i] for i in order], range(1, 13)),
            f"Never known in any of these worlds while they were watched: {esc(', '.join(never))}." if never else "")


def chain(arm, good, year):
    """How far down one good's chain the settled places get, at a year: the drop at each step."""
    settled, at = {}, {}
    for w in arm.measured:
        n = w.figure({"figure": ["supply.settled"]}, year)
        if n:
            settled[w.seed] = w
            stops = {k: w.figure({"figure": [f"supply.{good}.stops.{k}"]}, year) for k in measures.BROKEN}
            if good == "coal":  # coal has no craft to know: it is burned as it comes
                stops["in_use"] = 0
            left, line = n, {}  # whole places, so that none left is 0 and not a rounding error
            for stage, breaks in BROKEN_IN.items():
                left -= sum(stops[b] for b in breaks)
                line[stage] = left / n
            at[w.seed] = (line, {k: v / n for k, v in stops.items()})
    rows = [("Settled places", 1.0, None, None, "100%")]
    stages = STAGES if good != "coal" else {"in reach": STAGES["in reach"], "arriving": "And some is dug or sent, and burned"}
    for stage, words in stages.items():
        v = [line[stage] for line, _ in at.values()]
        rows.append((words, mean(v), min(v, default=None), max(v, default=None), num(mean(v), "share")))
    first = {k: mean(stops[k] for _, stops in at.values()) for k in measures.BROKEN}
    return rows, first, len(at)


def supply(ev, name):
    arm = ev.arms[name]
    year = arm.common
    out = []
    for good in ("copper", "iron", "coal"):
        rows, first, n = chain(arm, good, year)
        breaks = sorted(((v, k) for k, v in first.items() if v > 0 and k != "in_use"), reverse=True)
        words = "; ".join(f"{num(v, 'share')} {measures.BROKEN[k][0].lower() + measures.BROKEN[k][1:]}" for v, k in breaks[:3])
        table = f.table(["Where the chain first breaks", "Mean share of settled places"], [[measures.BROKEN[k], num(v, "share")] for v, k in breaks], (1,))
        out.append(figure(f"{good.capitalize()}, year {year:,}", f"Mean over {n} worlds, whiskers from the lowest to the highest. First breaks: {esc(words)}.",
                          f.bars(rows, left=290, right=60), table))
    steps = (("Settled places", "supply.settled"), ("Of 1,000 people or more", "supply.industry.thousand_people"), ("That also weave or work iron", "supply.industry.and_iron_or_cloth"),
             ("That also count value", "supply.industry.and_counting"), ("That also know workshops", "supply.industry.and_know_workshops"),
             ("That also use them", "supply.industry.and_use_them"), ("With steam engines", "supply.industry.engines"))
    rows = []
    for words, path in steps:
        v = list(arm.at({"figure": [path], "over": ["supply.settled"]}, year).values())
        rows.append((words, mean(v), min(v, default=None), max(v, default=None), num(mean(v), "share")))
    idle = {k: mean(arm.at({"figure": [f"supply.industry.idle.{k}"], "over": ["supply.industry.open"]}, year).values()) for k in WHY_IDLE}
    short = "; ".join(f"{num(v, 'share')} {WHY_IDLE[k]}" for k, v in sorted(idle.items(), key=lambda i: -i[1]) if v >= .005)
    out.append(figure(f"Workshops, year {year:,}", f"Mean over {len(v)} worlds, whiskers from the lowest to the highest." + (f" Of those standing: {esc(short)}." if short else ""),
                      f.bars(rows, left=290, right=60)))
    rows = []
    for k, words in FOOD.items():
        v = list(arm.at({"figure": [f"supply.food.stops.{k}"], "over": ["supply.settled"]}, year).values())
        rows.append((words, mean(v), min(v, default=None), max(v, default=None), num(mean(v), "share")))
    sent = arm.at({"figure": ["supply.food.facts.hungry_and_sent_nothing"], "over": ["supply.settled"]}, year)
    out.append(figure(f"Food, year {year:,}", f"What the past year brought each settled place. {num(mean(sent.values()), 'share')} were hungry and trade sent them nothing.",
                      f.bars(rows, left=290, right=60)))
    return f'<div class="grid2">{"".join(out)}</div>'


def outliers(ev, name):
    """The worlds farthest from the rest, each by one plain measure."""
    arm = ev.arms[name]
    year = arm.common
    home = {"figure": ["exploration.regions.home.ever", "exploration.regions.strait.ever"],
            "over": ["exploration.regions.home.reachable", "exploration.regions.strait.reachable"]}
    asks = [("Most people", {"figure": ["population.total"]}, "", max), ("Fewest people", {"figure": ["population.total"]}, "", min),
            ("Widest spread", home, "share", max), ("Narrowest spread", home, "share", min),
            ("Most peoples", {"figure": ["cultures.peoples"]}, "", max), ("Most practices in use", {"figure": ["cultures.practices.ever_used"]}, "", max),
            ("Fewest practices in use", {"figure": ["cultures.practices.ever_used"]}, "", min),
            ("Largest share in one place", {"figure": ["subsistence.sizes.largest_share"]}, "share", max),
            ("Hungriest", {"figure": ["health.hunger.people_share"]}, "share", max)]
    rows = []
    for words, spec, unit, pick in asks:
        values = arm.at(spec, year)
        if not values:
            continue
        seed = pick(values, key=lambda s: (values[s], -s if pick is max else s))
        w = next(w for w in arm.measured if w.seed == seed)
        cell = lambda s, u="": num(w.figure(s, year), u)
        rows.append([words, Raw(f'<button class="pick" data-world="{seed}">World {seed}</button>'), num(values[seed], unit), num(f.median(list(values.values())), unit),
                     cell({"figure": ["population.total"]}), cell(home, "share"), cell({"figure": ["supply.settled"]}), cell({"figure": ["cultures.practices.ever_used"]}),
                     w.watched])
    return f.table([f"At year {year}", "World", "It", "Median world", "People", "Reachable regions ever lived in", "Settled places", "Practices ever used", "Measured to"],
                   rows, range(2, 9)), year


def resolution(ev):
    """The same seeds at the same year on each grid: why the sets are never mixed."""
    arms = sorted({a.grid: a for a in reversed(ev.arms.values())}.values(), key=lambda a: -a.grid)  # the first set on each grid
    year = min(a.common for a in arms)
    seeds = set.intersection(*({w.seed for w in a.measured} for a in arms))
    asks = (("People", {"figure": ["population.total"]}, ""), ("Settled places", {"figure": ["settlements.villages"]}, ""),
            ("Median settled place", {"figure": ["subsistence.sizes.median"]}, ""), ("Reachable regions ever lived in",
             {"figure": ["exploration.regions.home.ever"], "over": ["exploration.regions.home.reachable"]}, "share"),
            ("Practices ever used", {"figure": ["cultures.practices.ever_used"]}, ""))
    rows = []
    for words, spec, unit in asks:
        row = [words]
        for a in arms:
            v = [v for s, v in a.at(spec, year).items() if s in seeds]
            row.append(f"{num(f.median(v), unit)} ({num(min(v), unit)} – {num(max(v), unit)})" if v else "–")
        rows.append(row)
    return f.table([f"Median (range), year {year:,}", *(LABEL.get(a.name, a.name).format(km=a.km) for a in arms)], rows, range(1, len(arms) + 1)), len(seeds), year


def repeats(ev):
    """Units run twice: how many gave every figure and every state hash again."""
    first, same, of = {}, 0, 0
    for r in ev.rows:
        metrics, unit = (r["result"] or {}).get("metrics"), r["unit"]
        key = (unit["seed"], unit["config"]["grid_level"], unit["horizon_years"], unit["sample_every_years"])
        if not metrics:
            continue
        if key in first:
            n = min(len(m["samples"]) for m in (first[key], metrics))  # one may have been cut short a sample earlier
            of += 1
            same += all(first[key][k][:n] == metrics[k][:n] for k in ("samples", "state_hashes"))
        first.setdefault(key, metrics)
    return f"{same} of {of} worlds run twice gave every figure and state hash again" if of else "none in this campaign"


def maps(ev):
    """Every world's regions for the page to draw: positions once, then a row each."""
    places, index, worlds = [], {}, {}
    for name in ("full", "screen"):
        for w in ev.arms[name].measured:
            rows = []
            for lat, lon, reach, counts, first, people, _groups, _farming in w.history["regions"]:
                if (lat, lon) not in index:
                    index[lat, lon] = len(places)
                    places.append([lat, lon])
                rows.append([index[lat, lon], reach if counts else reach + 4, -1 if first is None else first, round(people)])
            worlds[f"{name}-{w.seed}"] = {"r": [x for row in rows for x in row], "to": w.watched}
    return {"places": places, "worlds": worlds}


def health(ev, name):
    arm = ev.arms[name]
    years = [y for y in YEARS if y <= arm.common]
    years = sorted({*years, arm.common})
    asks = (("People in hungry groups", {"figure": ["health.hunger.people_share"]}, "share"), ("Food in store, years a person", {"figure": ["health.hunger.stores_years"]}, ""),
            ("Of settled places, short of water", {"figure": ["health.water.short_places"], "over": ["health.water.settled"]}, "share"),
            ("Of settled places, with foul water", {"figure": ["health.water.foul_places"], "over": ["health.water.settled"]}, "share"),
            ("Outbreaks so far", {"figure": ["health.sickness.outbreaks"]}, ""), ("Years so far that ended with fewer people", {"figure": ["health.years_falling"], "over": ["health.years_counted"]}, "share"),
            ("Worst yearly fall", {"figure": ["health.worst_yearly_fall"]}, "share"),
            ("Deaths of hunger, sickness, filth and storms, over births", {"figure": ["health.deaths"], "over": ["health.births"]}, "share"))
    rows = []
    for words, spec, unit in asks:
        row = [words]
        for y in years:
            v = list(arm.at(spec, y).values())
            row.append(f"{num(f.median(v), unit)} ({num(min(v), unit)} – {num(max(v), unit)})" if v else "–")
        rows.append(row)
    return f.table(["Median (range)", *(f"Year {y:,}" for y in years)], rows, range(1, len(years) + 1))


def units_table(ev):
    rows = []
    for r in ev.rows:
        result, state = r["result"], r["state"]
        res = (result or {}).get("resources") or {}
        rows.append([r["unit"]["work_unit_id"], state["state"] if state else "not run", result["progress_years"] if result else None,
                     f"{result['duration_s']:.0f}" if result else None, num(res.get("peak_memory_mb")), num(res.get("max_temperature_c")),
                     Raw(f"<code>{esc(result['metrics']['state_hash'])}</code>") if result and result.get("metrics") else None,
                     Raw(f"<code>{esc(result['checksum'][:16])}…</code>") if result else None, (state or {}).get("reason")])
    return f.table(["Unit", "Outcome", "Measured to, year", "Seconds", "MB", "°C", "State hash", "Checksum", "Reason"], rows, (2, 3, 4, 5))


def cost(ev, name):
    arm = ev.arms[name]
    series = {w.seed: [(row[0], row[1]) for row in w.result["resources"]["timeline"]] for w in arm.measured}
    return f.lines(series, " ", marks=((ev.c["limits"]["stop_after_s"], f"{ev.c['limits']['stop_after_s']} s: the job stops at its next sample"),))


def page(ev, words, params):
    c, full, screen = ev.c, ev.arms["full"], ev.arms["screen"]
    fill = ev.fill
    reach = {"figure": [f"exploration.regions.{r}.ever" for r in REACHABLE], "over": [f"exploration.regions.{r}.reachable" for r in REACHABLE]}
    paras = lambda items: "".join(f"<p>{fill(p)}</p>" for p in items)
    bullets = lambda items: "<ul>" + "".join(f"<li>{fill(p)}</li>" for p in items) + "</ul>"
    life, life_table = lifeways(ev, "full")
    life2, life2_table = lifeways(ev, "screen")
    strip1, strip1_table, never1 = milestones(ev, "full")
    strip2, strip2_table, never2 = milestones(ev, "screen")
    odd, odd_year = outliers(ev, "full")
    grids, grid_n, grid_year = resolution(ev)
    done = sum(n for s, n in ev.counts.items() if s in protocol.MEASURED)
    total = sum(ev.counts.values())
    seeds = [w.seed for w in full.measured]
    rank = "".join(
        f'<article class="finding"><div class="rank">{i}</div><div><h3>{fill(b["title"])}</h3><p class="kind"><span class="chip {k}">{esc(b["kind"])}</span> '
        f'<span>Evidence: {esc(b["strength"])}</span></p><dl><dt>What was seen</dt><dd>{fill(b["seen"])}</dd><dt>Why it matters</dt><dd>{fill(b["matters"])}</dd>'
        f'<dt>Where it comes from</dt><dd>{fill(b["cause"])}</dd><dt>What is not known</dt><dd>{fill(b["unknown"])}</dd></dl></div></article>'
        for i, b in enumerate(words["bottlenecks"], 1) for k in ["none" if b["kind"].startswith("Works") else "warn"])
    plan = f.table(["Experiment", "What would vary", "Range to try", "What would be read", "What could get worse"],
                   [[Raw(f"<b>{esc(e['name'])}</b>"), fill(e["varies"]), fill(e["range"]), fill(e["reads"]), fill(e["risks"])] for e in words["experiments"]])
    source = lambda p: f"{p['file'].rsplit('/', 1)[-1]}:{p['line']}"
    inventory = f.table(["Parameter", "Value", "Unit", "What it decides", "Affects", "Where", "Changed"],
                        [[Raw(f"<code>{esc(p['name'])}</code>") if p["named"] else "(unnamed)", Raw(f"<b>{esc(p['value'])}</b>"), p["unit"], p["decides"], p["affects"],
                          Raw(f'<code title="{esc(p["file"])}">{esc(source(p))}</code>'), "no"] for p in params])
    definitions = f.table(["Figure", "Unit", "What it is"], [[Raw(f"<code>{esc(p)}</code>"), u, w] for p, (u, w) in measures.SAMPLE.items()])
    tiles = "".join(f"<div><b>{fill(t['value'])}</b><span>{fill(t['says'])}</span></div>" for t in words["tiles"])
    options = "".join(f'<option value="{s}">World {s}</option>' for s in seeds)
    sections = [
        ("Answer", "answer", f'<p class="lead">{fill(words["lead"])}</p><div class="tiles">{tiles}</div>{paras(words["answer"])}'
                             f'<p class="note">{fill(words["decide"])}</p>'),
        ("What was run", "run", f'{paras(words["run"])}{coverage(ev)}<h3>Worlds still measured at each milestone year</h3>{survived(ev)}'
                                f'<p class="note">{fill(words["censoring"])}</p>'),
        ("Scorecard", "scorecard", f'<p><b>Every range here is proposed. None is approved.</b> {fill(words["scorecard"])}</p>{scorecard(ev)}'
                                   '<p class="note">Uncertainty is a 95% interval: for the median world from ranks, for a share of worlds Wilson’s. '
                                   'Years to a milestone allow for worlds whose watch ended first (Kaplan and Meier), and are left out where fewer than a fifth were still watched.</p>'),
        ("Histories", "histories", paras(words["histories"])
         + trajectories(ev, "People", "Each line is one world; the scale multiplies by ten at each step.", {"figure": ["population.total"]}, log=True)
         + trajectories(ev, "Reachable regions ever lived in", "Of the regions at least a quarter habitable, on the home landmass or over water of at most 100 km.", reach, "share", high=1.0)
         + trajectories(ev, "Settled places", "One can hold thousands of people and stands for a district about 28 km across.", {"figure": ["settlements.villages"]}, log=True)
         + trajectories(ev, "Peoples", "Living peoples, each with ways of its own.", {"figure": ["cultures.peoples"]})
         + trajectories(ev, "Practices ever used", "Of 51.", {"figure": ["cultures.practices.ever_used"]}, high=51)),
        ("How people live", "lifeways", paras(words["lifeways"])
         + figure("Where people live, full resolution", "Mean share of all people over the worlds.", life, life_table)
         + figure("Where people live, coarse screen", "Mean share of all people over the worlds.", life2, life2_table)
         + trajectories(ev, "Middle size of a settled place", "People in the median settled place of each world.", {"figure": ["subsistence.sizes.median"]}, log=True)
         + trajectories(ev, "Share of everyone in the largest place", "", {"figure": ["subsistence.sizes.largest_share"]}, "share", high=1.0)),
        ("Where people went", "maps", paras(words["maps"])
         + figure("Land within reach, and land lived in by year 500", "Regions about 220 km across, full resolution. One dot for each world; the scale across multiplies by ten.",
                  f.scatter({w.seed: (w.figure({"figure": reach["over"]}, 0), w.figure({"figure": reach["figure"]}, 500)) for w in full.measured if 500 in w.samples},
                            "Regions within reach", "Regions ever lived in"))
         + "<h3>World by world</h3>"
         + '<div class="mapbar"><label>World <select id="mapworld"></select></label><label>Set <select id="mapset"><option value="full">Full resolution</option>'
           '<option value="screen">Coarse screen</option></select></label><span id="mapsays"></span></div><canvas id="map" height="500"></canvas>'
           '<div class="maplegend" id="maplegend"></div><h3>Six worlds side by side, full resolution</h3><div class="small" id="small"></div>'),
        ("Milestones", "milestones", paras(words["milestones"])
         + figure("Full resolution", "One dot for each world. The bar is the middle half of worlds, the tick the median.", strip1, strip1_table, never1)
         + figure("Coarse screen", "The same, watched for longer.", strip2, strip2_table, never2)),
        ("What people know", "knowledge", paras(words["knowledge"])
         + figure("Full resolution", "From the year half the worlds first knew it (open) to the year half first used it (filled). An open ring alone: half never used it.", *knowledge(ev, "full"))
         + "<details><summary>Coarse screen</summary>" + figure("Coarse screen", "The same, watched for longer.", *knowledge(ev, "screen")) + "</details>"),
        ("Supply chains", "supply", paras(words["supply"]) + "<h3>Full resolution</h3>" + supply(ev, "full") + "<h3>Coarse screen</h3>" + supply(ev, "screen")),
        ("Health", "health", paras(words["health"]) + "<h3>Full resolution</h3>" + health(ev, "full") + "<h3>Coarse screen</h3>" + health(ev, "screen")),
        ("Unusual worlds", "outliers", paras(words["outliers"]) + odd),
        ("Bottlenecks, ranked", "bottlenecks", paras(words["ranking"]) + rank),
        ("Resolution matters", "resolution", paras(words["resolution"]) + grids + f'<p class="note">The {grid_n} seeds run on every grid, all at year {grid_year}.</p>'),
        ("Parameters", "parameters", f'<p><b>No parameters were changed.</b> {fill(words["parameters"])}</p>{inventory}'),
        ("Proposed experiments", "experiments", paras(words["plan"]) + plan + bullets(words["plan_rules"])),
        ("Longer histories", "longer", paras(words["longer"])),
        ("Limits of this evidence", "limits", bullets(words["limits"])),
        ("Questions for you", "questions", bullets(words["questions"])),
        ("Evidence", "evidence", f'{paras(words["evidence"])}'
         + f.table(["Identity", "Value"], [
             ["Campaign", Raw(f"<code>{esc(c['campaign_id'])}</code>, declared {esc(c['declared'])}")], ["Manifest SHA-256", Raw(f"<code>{protocol.digest(c)}</code>")],
             ["Rules (Phase 8)", Raw(f"<code>{esc(c['rules']['commit'])}</code>")], ["Runner built from", Raw(f"<code>{esc(c['build']['commit'])}</code>, {esc(c['build']['platform'])}, {esc(c['build']['compiler'])}")],
             ["Runner SHA-256", Raw(f"<code>{esc(c['build']['files']['societas_research'])}</code>")], ["Built by", c["build"]["source"]],
             ["Limits of a job", ", ".join(f"{k} {v}" for k, v in c["limits"].items())], ["World", "; ".join(f"{k}: {v}" for k, v in c["world"].items())],
             ["Seeds", "; ".join(f"{k}: {', '.join(map(str, v))}" for k, v in c["seeds"].items())],
             ["Units", ", ".join(f"{n} {s}" for s, n in sorted(ev.counts.items()))], ["Checked again for this page", f"{total} units, {len(ev.wrong)} problems"], ["Repeats", repeats(ev)]])
         + f'<div class="pair"><div><h4>Seconds to reach a year, full resolution</h4>{cost(ev, "full")}</div><div><h4>Coarse screen</h4>{cost(ev, "screen")}</div></div>'
         + f"<details><summary>Every work unit</summary>{units_table(ev)}</details><details><summary>What every figure is</summary><p>{esc(measures.REACH)}.</p>{definitions}</details>"),
    ]
    nav = "".join(f'<a href="#{i}">{esc(t)}</a>' for t, i, _ in sections)
    body = "".join(f'<section id="{i}"><h2>{esc(t)}</h2>{b}</section>' for t, i, b in sections)
    data = json.dumps({"maps": maps(ev), "six": words["six_maps"]}, separators=(",", ":"))
    return PAGE.replace("@TITLE@", esc(words["title"])).replace("@UNDER@", esc(words["under"].format(done=done, total=total))).replace("@NAV@", nav).replace(
        "@OPTIONS@", options).replace("@BODY@", body).replace("@DATA@", data.replace("</", "<\\/"))


with open(os.path.join(HERE, "report.html"), encoding="utf-8") as _f:
    PAGE = _f.read()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("id")
    parser.add_argument("--findings", required=True)
    parser.add_argument("--queue", default=research.default_queue())
    parser.add_argument("--out", help="default: the campaign's own folder, report/")
    args = parser.parse_args(argv)
    station = campaign.Station(args.queue)
    try:
        ev = Evidence(station, args.id)
        if ev.wrong:
            raise research.Refused("the evidence does not check out: " + "; ".join(ev.wrong[:5]))
        out = args.out or os.path.join(station.folder(args.id), "report")
        os.makedirs(out, exist_ok=True)
        params = parameters.inventory(ev.c["rules"]["commit"], campaign.ROOT)
        text = page(ev, protocol.read(args.findings), params)
        with open(os.path.join(out, "report.html"), "w", encoding="utf-8", newline="\n") as file:
            file.write(text)
        judged = [{**t, "observed": ev.judge(t)} for t in ev.c["targets"]]
        with open(os.path.join(out, "scorecard.json"), "w", encoding="utf-8", newline="\n") as file:
            json.dump({"campaign": args.id, "sha256": protocol.digest(ev.c), "status": "proposed, not approved", "targets": judged}, file, indent=1)
        with open(os.path.join(out, "parameters.json"), "w", encoding="utf-8", newline="\n") as file:
            json.dump({"commit": ev.c["rules"]["commit"], "changed": [], "parameters": params}, file, indent=1)
        names = station.export(ev.c, out)
        print(f"{os.path.join(out, 'report.html')} ({len(text) / 1e6:.1f} MB), scorecard.json, parameters.json, {', '.join(names)}")
        return 0
    except (research.Refused, protocol.Invalid, OSError, KeyError, ValueError) as error:
        print(f"report: {type(error).__name__}: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())

"""Checks the draft technology web and tries its rules on paper worlds.

A design tool: the game does not use it. The web is docs/technology-web/web.toml
and the rules are explained in docs/technology-web.md. The society below is a
crude stand-in (18 regions, a few numbers each), good for asking whether the web
hangs together and whether histories differ, not for tuning the game.

    py -3.12 tools/technology-web.py check             the web is sound: no unknown names, no dead ends
    py -3.12 tools/technology-web.py worlds [count]    many worlds: when things come, and how histories differ
    py -3.12 tools/technology-web.py trace [seed]      one world's firsts, each with its cause
"""

import hashlib
import math
import multiprocessing
import os
import pathlib
import re
import sys
import tomllib

WEB = pathlib.Path(__file__).resolve().parent.parent / "docs" / "technology-web" / "web.toml"
SCENARIOS = WEB.with_name("scenarios.md")
STEP = 5            # years between two looks at a region
END = 4000          # years a paper world runs
SHAPE = 3           # the threshold's gamma shape: extra people help, by a cube root
RESOURCES = {"copper", "tin", "arsenic", "iron", "bogiron", "lodestone", "obsidian", "gold", "silver", "coal", "crystal"}
RARE = {"tin", "arsenic", "lodestone", "obsidian", "gold", "silver", "crystal", "copper", "coal"}
KINDS = {"grain", "marshgrain", "root", "flock", "grazer", "coldherd"}
MOVES = {"wild", "field", "herd", "reach"}


def load():
    web = tomllib.loads(WEB.read_text(encoding="utf-8"))
    web["by"] = {e["id"]: e for e in web["entry"]}
    return web


# --- Needs -----------------------------------------------------------------------------------------

def alternatives(token):
    return token.split("|")


def holds(token, known, means, stuff, kinds, heard=()):
    """Whether one need is met: any of its alternatives."""
    for t in alternatives(token):
        if ">=" in t:
            name, level = t.split(">=")
            ok = means.get(name, 0.0) >= float(level) - 1e-9
        elif t.startswith("res:"):
            ok = t[4:] in stuff
        elif t.startswith("kind:"):
            ok = t[5:] in kinds
        elif t.startswith("heard:"):
            ok = t[6:] in heard
        elif t == "fuel":
            ok = "fuel" in stuff
        else:
            ok = t in known
        if ok:
            return True
    return False


def reachable(web, stuff, kinds, without=()):
    """Everything a place could ever come to with these materials and living kinds."""
    known, means, grew = set(), {}, True
    while grew:
        grew = False
        for e in web["entry"]:
            if e["id"] in known or e["id"] in without:
                continue
            args = (known, means, stuff, kinds)
            if all(holds(t, *args) for t in e.get("needs", []) + e.get("takes", [])) and any(
                all(holds(t, *args) for t in r.get("needs", [])) for r in e["routes"]
            ):
                known.add(e["id"])
                for m, v in e.get("gives", {}).items():
                    means[m] = max(means.get(m, 0.0), v)
                grew = True
    return known, means


def check(web):
    bad = []
    for e in web["entry"]:
        where = e["id"]
        tokens = e.get("needs", []) + e.get("takes", []) + [t for r in e["routes"] for t in r.get("needs", [])]
        for t in (a for token in tokens for a in alternatives(token)):
            if ">=" in t:
                known_name = t.split(">=")[0] in web["means"]
            elif t.startswith("res:"):
                known_name = t[4:] in RESOURCES
            elif t.startswith("kind:"):
                known_name = t[5:] in KINDS
            else:
                known_name = t == "fuel" or t.removeprefix("heard:") in web["by"]
            if not known_name:
                bad.append(f"{where}: unknown need {t}")
        for s in [s for r in e["routes"] for s in r["push"]] + list(e["uses"]):
            if s not in web["signals"]:
                bad.append(f"{where}: unknown signal {s}")
        bad += [f"{where}: unknown means {m}" for m in e.get("gives", {}) if m not in web["means"]]
        bad += [f"{where}: unknown number {m}" for m in e.get("does", {}) if m not in MOVES]
        if e["carry"] not in ("sight", "taught", "kept", "seed") or not 1 <= e["grade"] <= len(web["years"]):
            bad.append(f"{where}: bad carry or grade")
    if len(web["by"]) != len(web["entry"]):
        bad.append("two entries share an id")

    # The scenario catalogue names entries on its *Web:* lines; each must exist, and each entry should be told somewhere.
    told = set()
    for line in SCENARIOS.read_text(encoding="utf-8").splitlines():
        if line.startswith("*") and "Web: " in line:
            told |= set(re.findall(r"`(\w+)`", line.split("Web: ")[1].split("Not in the draft")[0]))
    bad += [f"scenarios.md: no entry {i}" for i in sorted(told - set(web["by"]))]
    untold = [i for i in web["by"] if i not in told]

    everything = RESOURCES | {"fuel"}
    all_known, best = reachable(web, everything, KINDS)
    bad += [f"{i}: nothing leads to it" for i in web["by"] if i not in all_known]
    routes = sum(len(e["routes"]) for e in web["entry"])
    several = sum(len(e["routes"]) > 1 for e in web["entry"])
    print(f"{len(web['entry'])} entries, {routes} routes; {several} entries can be reached more than one way")
    print(f"told in a scenario: {len(told & set(web['by']))}; in none: {', '.join(untold) or 'none'}")

    # The dead-end rule: with no rare material and no living kind that could be missing, half of
    # each means must still be within reach, but for those listed as allowed to be out of reach.
    print("\nwhat is lost to a place that never gets one thing, not even by trade:")
    for name in sorted(RARE):
        known, means = reachable(web, everything - {name}, KINDS)
        lost = sorted(all_known - known)
        low = [f"{m} {means.get(m, 0):.2f} (of {best[m]:.2f})" for m in best if means.get(m, 0) < best[m] - 0.05]
        print(f"  no {name:9} {len(lost):2} entries: {', '.join(lost) or 'none'}" + (f"; {'; '.join(low)}" if low else ""))
    bare_known, bare = reachable(web, {"fuel", "bogiron"}, {"root"})
    print(f"\nwith no rare material and no herd or grain: {len(bare_known)} of {len(web['entry'])} entries are within reach")
    print("  means within reach: " + ", ".join(f"{m} {bare.get(m, 0):.2f}" for m in web["means"]))
    may_lack = {"traction", "pack", "optics"}
    for m in web["means"]:
        if bare.get(m, 0) < 0.45 and m not in may_lack:
            bad.append(f"means {m}: only {bare.get(m, 0):.2f} without rare materials (dead-end rule)")
    print("\n" + ("SOUND" if not bad else "PROBLEMS:\n  " + "\n  ".join(bad)))
    return not bad


# --- Paper worlds ----------------------------------------------------------------------------------

# Each region: a name, its land (signals that stand still), and what lies or lives there.
REGIONS = {
    "flood valley": (dict(river=1, flood=1, dry=0.7, field=0.8, fish=0.4, rich=0.3, grass=0.3, forest=0.1), "", "grain"),
    "dry grassland": (dict(grass=1, dry=0.8, field=0.25, rich=0.3, cold=0.3), "", "flock grazer"),
    "copper hills": (dict(upland=0.8, ore=1, forest=0.5, field=0.3, river=0.3, rich=0.4, cold=0.3), "copper arsenic silver iron", "flock"),
    "forest plain": (dict(forest=1, field=0.7, river=0.6, rich=0.5, cold=0.4, fish=0.3), "bogiron", "grazer"),
    "sheltered coast": (dict(coast=0.9, field=0.6, fish=0.5, forest=0.5, rich=0.4, crossing=0.3, dry=0.3), "crystal", ""),
    "salmon straits": (dict(coast=1, fish=1, rich=0.9, forest=0.9, cold=0.5, crossing=0.5, field=0.35, river=0.6), "", ""),
    "cold north": (dict(cold=1, rich=0.5, grass=0.4, fish=0.5, coast=0.4, forest=0.4), "bogiron", "coldherd"),
    "tin moors": (dict(upland=0.5, ore=0.7, cold=0.5, coast=0.6, fish=0.5, field=0.3, rich=0.4, forest=0.3), "tin iron", ""),
    "high plateau": (dict(upland=1, cold=0.6, ore=0.8, field=0.5, dry=0.4, grass=0.5, rich=0.2), "copper tin gold silver", "coldherd root"),
    "lake basin": (dict(river=0.8, field=0.8, fish=0.5, rich=0.4, dry=0.3, forest=0.4, upland=0.3), "", "grain"),
    "rain forest": (dict(forest=1, rich=0.7, river=0.8, fish=0.6, field=0.4), "gold", "root"),
    "fire coast": (dict(coast=0.8, ore=0.5, field=0.6, fish=0.6, rich=0.5, crossing=0.6, forest=0.5), "obsidian arsenic copper", ""),
    "stony desert": (dict(dry=1, grass=0.3, field=0.2, upland=0.3, rich=0.15), "gold", ""),
    "warm river": (dict(river=1, flood=0.6, field=0.9, rich=0.5, forest=0.5, fish=0.5, coast=0.5), "", "marshgrain grazer"),
    "red hills": (dict(ore=1, upland=0.6, forest=0.6, field=0.5, river=0.6, rich=0.4, cold=0.3), "iron lodestone coal", ""),
    "near isles": (dict(coast=1, crossing=1, fish=0.9, field=0.35, rich=0.5, forest=0.5), "obsidian", ""),
    "middle isles": (dict(coast=1, crossing=1, fish=0.9, field=0.3, rich=0.5, forest=0.6), "", "root"),
    "far island": (dict(coast=0.9, crossing=0.5, fish=0.7, field=0.4, rich=0.5, forest=0.5), "", ""),
}
# Neighbours: how easily goods and people pass, 0 to 1. A sea way also asks for boats and a heading.
LAND = [("flood valley", "dry grassland", 0.8), ("flood valley", "copper hills", 0.5), ("dry grassland", "copper hills", 0.5),
        ("dry grassland", "forest plain", 0.6), ("forest plain", "sheltered coast", 0.7), ("forest plain", "copper hills", 0.5),
        ("sheltered coast", "salmon straits", 0.4), ("forest plain", "cold north", 0.4), ("cold north", "salmon straits", 0.3),
        ("high plateau", "lake basin", 0.5), ("lake basin", "rain forest", 0.4), ("high plateau", "fire coast", 0.4),
        ("lake basin", "warm river", 0.5), ("warm river", "red hills", 0.7), ("stony desert", "lake basin", 0.4),
        ("stony desert", "warm river", 0.4), ("fire coast", "rain forest", 0.4)]
SEA = [("sheltered coast", "tin moors", 0.7, 0.35, 0.0), ("salmon straits", "tin moors", 0.5, 0.55, 0.35),
       ("fire coast", "near isles", 0.7, 0.35, 0.0), ("near isles", "middle isles", 0.6, 0.55, 0.35),
       ("salmon straits", "near isles", 0.5, 0.6, 0.6), ("middle isles", "far island", 0.4, 0.6, 0.6),
       ("sheltered coast", "warm river", 0.5, 0.6, 0.6)]


def unit(*key):
    h = hashlib.blake2b(repr(key).encode(), digest_size=8).digest()
    return (int.from_bytes(h, "big") + 0.5) / 2.0**64


def threshold(*key):
    """How much working out this place needs for this thing: 1 on average, fixed from the start."""
    return -sum(math.log(unit(*key, i)) for i in range(SHAPE)) / SHAPE


def clip(v, lo=0.0, hi=1.0):
    return max(lo, min(hi, v))


class Region:
    def __init__(self, seed, name):
        land, stuff, kinds = REGIONS[name]
        self.name, self.land = name, land
        self.stuff, self.kinds = set(stuff.split()), set(kinds.split())
        self.known, self.use, self.idle, self.fit = {}, {}, {}, {}
        self.work, self.heard = {}, {}
        self.people = 0.5
        self.rank, self.league, self.war, self.sick = 0.1, 0.3, 0.0, 0.0
        self.rite = 0.15 + 0.6 * unit(seed, name, "rite")
        self.trade = self.strangers = 0.0
        self.means = {}

    def used(self, e, least=0.25):
        return self.use.get(e, 0.0) >= least

    def signals(self, web):
        s = dict.fromkeys(web["signals"], 0.0) | self.land
        moved = dict.fromkeys(MOVES, 0.0)
        for i, u in self.use.items():
            for m, v in web["by"][i].get("does", {}).items():
                moved[m] += v * u
        wild = (0.2 + s["rich"] + 1.6 * s["fish"]) * (1 + moved["wild"])
        fields = 9.0 * max(s["field"], s["flood"]) * moved["field"]
        herds = 4.0 * max(s["grass"], 0.4 * s["upland"], 0.5 * s["cold"]) * moved["herd"] * (0.3 + 0.7 * bool(self.kinds & {"flock", "grazer", "coldherd"}))
        self.feeds = wild + fields + herds
        self.farmed = fields / self.feeds
        # People of the wild keep their numbers under what the land gives; field families fill it.
        self.room = self.feeds * (0.62 + 0.38 * self.farmed)
        # Fields look worth the work only as the wild food runs short, or once they feed most people.
        crowd = self.people / self.feeds
        s["crowd"] = clip((crowd - 0.45) / 0.45)
        s["slack"] = clip(1.05 - 0.8 * crowd + 0.35 * self.means.get("keep", 0) - 0.25 * s["dry"])
        s["trade"] = clip(self.trade * (1 + moved["reach"]))
        s["strangers"] = clip(self.strangers)
        s["town"] = clip((self.people - 1.5) / 7.0 + 0.35 * s["trade"] - 0.15)
        s["craft"] = clip(0.15 + 0.5 * s["town"] + 0.3 * s["slack"] + 0.25 * s["trade"])
        s["far"] = clip(self.people / 8.0 + 0.3 * s["upland"])
        s["bare"] = clip(1 - s["forest"] + 0.5 * s["town"] - 0.6 * self.use.get("coppice", 0))
        s["rank"], s["league"], s["war"], s["sick"], s["rite"] = self.rank, self.league, self.war, self.sick, self.rite
        return s


def run(web, seed):
    regions = {n: Region(seed, n) for n in REGIONS}
    log = []

    def learn(r, e, year, how, why):
        r.known[e["id"]], r.idle[e["id"]] = year, 0
        log.append((year, r.name, e["id"], how, why))

    met = set()
    for year in range(0, END, STEP):
        ways = [(regions[a], regions[b], w, "land") for a, b, w in LAND]
        for a, b, w, hull, heading in SEA:
            ra, rb = regions[a], regions[b]
            crew = max((r for r in (ra, rb)), key=lambda r: r.means.get("hull", 0) + r.means.get("heading", 0))
            if crew.means.get("hull", 0) >= hull and crew.means.get("heading", 0) >= heading:
                ways.append((ra, rb, w, "sea"))
                if (a, b) not in met:
                    met.add((a, b))
                    log.append((year, a, None, "met", b))
        reach = {n: 0.0 for n in regions}
        for a, b, w, _ in ways:
            for x, y in ((a, b), (b, a)):
                reach[x.name] += w * clip(0.25 + 0.12 * y.people)
        supply = {n: set(r.stuff) for n, r in regions.items()}
        for _ in range(2):   # goods pass through two neighbours at most
            nxt = {n: set(s) for n, s in supply.items()}
            for a, b, w, _ in ways:
                if w * (0.4 + clip(0.5 * (a.trade + b.trade))) > 0.35:
                    nxt[a.name] |= supply[b.name]
                    nxt[b.name] |= supply[a.name]
            supply = nxt
        for r in regions.values():
            r.trade = clip(0.28 * reach[r.name])
            r.strangers = clip(0.8 * r.trade + 0.4 * sum(k == "sea" for a, b, _, k in ways if r in (a, b)))
            r.means = {}
            for i, u in r.use.items():
                if u >= 0.25:
                    for m, v in web["by"][i].get("gives", {}).items():
                        r.means[m] = max(r.means.get(m, 0.0), v)
            s = r.signals(web)
            stuff = supply[r.name] | ({"fuel"} if s["forest"] >= 0.3 or r.used("coppice") or r.used("coal_fire") else set())
            args = (r.known, r.means, stuff, r.kinds, r.heard)
            for e in web["entry"]:
                i = e["id"]
                can = all(holds(t, *args) for t in e.get("needs", []))
                if i not in r.known and can:
                    # Working it out: every route that is open adds its push.
                    best, whole = None, 0.0
                    for route in e["routes"]:
                        if all(holds(t, *args) for t in route.get("needs", [])):
                            push = clip(sum(w * s[k] for k, w in route["push"].items()))
                            whole += push
                            if best is None or push > best[0]:
                                best = (push, route)
                    if best and best[0] > 0.3:
                        open_minds = 1.0 + 0.6 * r.means.get("school", 0) + (0.8 if i in r.heard else 0.0)
                        r.work[i] = r.work.get(i, 0.0) + STEP * min(1.3, whole) * open_minds / web["years"][e["grade"] - 1]
                        if r.work[i] >= threshold(seed, r.name, i):
                            top = sorted(best[1]["push"], key=lambda k: -best[1]["push"][k] * s[k])[:2]
                            learn(r, e, year, "worked out", (best[1]["by"], top))
                # Taking it up, or letting it go.
                if i in r.known:
                    fit = max(w * s[k] for k, w in e["uses"].items())
                    if "field" in e.get("does", {}) and "crowd" in e["uses"]:
                        fit = max(fit, 1.6 * r.farmed)      # those who live by fields keep them
                    r.fit[i] = fit + 0.15 * r.use.get(i, 0.0)          # what is already done is easier to keep doing
                    goal = clip((fit - 0.3) / 0.35) if can and all(holds(t, *args) for t in e.get("takes", [])) else 0.0
                    u = r.use.get(i, 0.0)
                    r.use[i] = min(goal, u + STEP / 60) if u < goal else max(goal, u - STEP / 120)
                    r.idle[i] = 0 if r.use[i] >= 0.1 else r.idle.get(i, 0) + STEP
                    # Only a hard craft, in a small place, with no writing and no neighbour who still does it, is lost.
                    near = any(o.used(i) for a, b, _, _ in ways if r in (a, b) for o in (a, b))
                    if r.idle[i] > 400 and e["carry"] in ("taught", "kept") and e["grade"] >= 2 and r.people < 3 \
                            and r.means.get("record", 0) < 0.6 and not near:
                        if unit(seed, r.name, i, "lost", year // 100) < 0.05:
                            log.append((year, r.name, i, "forgotten", ""))
                            del r.known[i], r.use[i]
                            r.work[i] = 0.4 * r.work.get(i, 0.0)
                            r.heard[i] = r.name
            # A place has only so many hands: past that the worst fitting crafts lapse, and goods must be bought.
            hands = 16 + 34 * s["town"] + 8 * s["trade"]
            for i in sorted(r.use, key=lambda i: (-r.fit.get(i, 0), i))[int(hands):]:
                r.use[i] = max(0.0, r.use[i] - 2 * STEP / 60)
            # The people and how they decide.
            r.people = clip(r.people * (1 + 0.004 * STEP * (1 - r.people / r.room)), 0.2, 40)
            kept = sum(r.use.get(i, 0) for i in ("flood_calendar", "sky_tables")) / 2
            store = r.farmed * r.means.get("keep", 0)
            want = clip(0.35 * s["town"] + 0.45 * store + 0.35 * kept + 0.25 * r.war - 0.35 * r.use.get("great_council", 0))
            r.rank += 0.01 * STEP * (want - r.rank)
            r.league += 0.01 * STEP * (clip(0.25 + 0.3 * s["trade"] + 0.4 * r.use.get("great_council", 0)
                                            + 0.3 * r.use.get("ditches", 0) - 0.4 * r.rank) - r.league)
            r.war = clip(r.war - STEP / 120)
            r.sick = clip(r.sick - STEP / 150)
            if unit(seed, r.name, "war", year) < 0.006 * s["crowd"] * (0.3 + s["strangers"]):
                r.war = 1.0
            if unit(seed, r.name, "sick", year) < 0.012 * s["town"] * (0.3 + s["trade"]) * (1 - 0.6 * r.means.get("clean", 0)):
                r.sick = 1.0
        # What passes between neighbours.
        for a, b, w, _ in ways:
            for giver, taker in ((a, b), (b, a)):
                for k in giver.kinds - taker.kinds:
                    if unit(seed, giver.name, taker.name, k, year) < 0.012 * w:
                        taker.kinds.add(k)
                for i, u in giver.use.items():
                    if u < 0.25 or i in taker.known:
                        continue
                    e = web["by"][i]
                    taker.heard.setdefault(i, giver.name)
                    span = {"sight": 90, "seed": 150, "taught": 260, "kept": 900}[e["carry"]]
                    key = ("from", i)
                    taker.work[key] = taker.work.get(key, 0.0) + STEP * w * u * (0.4 + taker.trade) / span
                    if taker.work[key] >= threshold(seed, taker.name, i, "from"):
                        learn(taker, e, year, "learned", (giver.name, []))
    return regions, log


def words(web, line):
    year, where, i, how, why = line
    if how == "met":
        return f"{year:5}  {where} and {why}: boats reach the other shore"
    name = web["by"][i]["name"]
    if how == "worked out":
        return f"{year:5}  {where}: {name}, worked out: {why[0]} ({', '.join(why[1])})"
    if how == "learned":
        return f"{year:5}  {where}: {name}, learned from the {why[0]}"
    return f"{year:5}  {where}: {name}, forgotten"


def trace(web, seed, only=()):
    regions, log = run(web, seed)
    for line in log:
        if not only or line[1] in only or line[4] in only:
            print(words(web, line))
    print("\nat the end:")
    for r in regions.values():
        if only and r.name not in only:
            continue
        idle = [i for i in r.known if r.use.get(i, 0) < 0.25]
        print(f"{r.name}: people {r.people:.1f}, fields give {100 * r.farmed:.0f}% of the food, rank {r.rank:.2f}, league {r.league:.2f}, "
              f"uses {sum(u >= 0.25 for u in r.use.values())}; known and not used: {', '.join(idle) or 'none'}")


def summary(seed):
    """What `worlds` needs from one world, small enough to pass between processes."""
    regions, log = run(load(), seed)
    return log, [({i for i, u in r.use.items() if u >= 0.25}, len(r.known), r.farmed) for r in regions.values()]


def worlds(web, count):
    first = {i: [] for i in web["by"]}
    alone, used, routes, unfarmed, gaps, idle, lost = dict.fromkeys(web["by"], 0), dict.fromkeys(web["by"], 0), {}, 0, [], 0, 0
    known_total = 0
    with multiprocessing.Pool(max(1, (os.cpu_count() or 2) // 2)) as pool:
        done = pool.map(summary, range(1, count + 1), chunksize=1)
    for log, places in done:
        firsts = {}
        for year, where, i, how, why in log:
            lost += how == "forgotten"
            if how == "worked out":
                firsts.setdefault(i, year)
                alone[i] += 1
                routes[(i, why[0])] = routes.get((i, why[0]), 0) + 1
        for i, y in firsts.items():
            first[i].append(y)
        sets = []
        for now, knows, farmed in places:
            sets.append(now)
            for i in now:
                used[i] += 1
            unfarmed += farmed < 0.2
            idle += knows - len(now)
            known_total += knows
        gaps += [1 - len(a & b) / max(1, len(a | b)) for n, a in enumerate(sets) for b in sets[n + 1:]]
    n = len(REGIONS)
    print(f"{count} worlds of {n} regions, {END} years each\n")
    print(f"{'entry':18}{'worlds with it':>15}{'first year, middle':>20}{'10% to 90% of worlds':>23}{'worked out alone in':>21}{'regions using it':>18}")
    order = sorted(first, key=lambda i: sorted(first[i])[len(first[i]) // 2] if first[i] else 9e9)
    for i in order:
        y = sorted(first[i])
        if y:
            print(f"{i:18}{100 * len(y) // count:>14}%{y[len(y) // 2]:>20}{f'{y[len(y) // 10]} to {y[len(y) * 9 // 10]}':>23}"
                  f"{alone[i] / count:>12.1f} regions{100 * used[i] / count / n:>17.0f}%")
        else:
            print(f"{i:18}{'0%':>15}")
    print("\nroutes never taken: " + (", ".join(f"{e['id']} ({r['by']})" for e in web["entry"] for r in e["routes"]
                                                 if (e["id"], r["by"]) not in routes) or "none"))
    gaps.sort()
    print(f"two regions of one world differ in {100 * gaps[len(gaps) // 2]:.0f}% of what either uses (middle of all pairs)")
    print(f"regions living mostly without fields at the end: {100 * unfarmed / count / n:.0f}%")
    print(f"known and not used: {100 * idle / known_total:.0f}% of what is known; forgotten {lost / count:.1f} times a world")


if __name__ == "__main__":
    task = sys.argv[1] if len(sys.argv) > 1 else "check"
    data = load()
    if task == "check":
        sys.exit(0 if check(data) else 1)
    elif task == "worlds":
        worlds(data, int(sys.argv[2]) if len(sys.argv) > 2 else 40)
    elif task == "trace":
        trace(data, int(sys.argv[2]) if len(sys.argv) > 2 else 1, sys.argv[3:])
    else:
        sys.exit(__doc__)

"""What people ate, against the land they lived on, and how communities chose: a digest of `--audit` runs (sim/research/
audit.cpp) of the six development seeds, for the report (dawn_report.py). It explains and tests nothing.

    dawn_audit.py run <folder> [--runner <path>]     makes the runs: Phase 7's model and the refined one, six seeds, two threads each
    dawn_audit.py digest <folder> <out.json>
"""
import argparse
import csv
import json
import subprocess
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import protocol

ROOT = Path(__file__).resolve().parents[2]
SEEDS = (1, 3, 7, 9, 13, 22)
ARMS = ("all", "refined")
FOODS = ("fish", "wild", "herd", "grain")
VILLAGE = 3  # people::Home: 1 a band, 2 a camp
YEARS = (100, 200, 300, 500)
# The settings, told apart by the cell a community stands in: its water first, then what grows there.
DRY = {"Savanna", "Grassland", "Shrubland", "Temperate desert", "Hot desert", "Tundra"}
SETTINGS = (("shore", "Sea or lake shore"), ("great", "River of 8 km3 a year or more"), ("small", "Smaller river"),
            ("forest", "Inland forest"), ("open", "Inland grass, scrub and dry land"))
KINDS = {"best_pressure": "pressure", "best_autonomy": "autonomy", "best_opportunity": "opportunity", "best_resilience": "resilience",
         "best_exploration": "exploration", "best_journey": "journey", "best_doubt": "doubt", "best_attachment": "attachment"}


def run(folder, runner):
    folder.mkdir(parents=True, exist_ok=True)

    def one(job):
        arm, seed = job
        at = folder / f"{arm}-s{seed}"
        done = subprocess.run([str(runner), "--data", str(ROOT / "game/assets/terrain/worn_land.bin"), "--seed", str(seed), "--years", "500",
                               "--sample-every", "10", "--grid-level", "8", "--threads", "2", "--metrics", ",".join(protocol.EARLY_METRICS),
                               "--dawn", arm, "--audit", str(at)], capture_output=True, check=True)
        at.with_suffix(".json").write_bytes(done.stdout.splitlines()[-1])
        return at.name

    with ThreadPoolExecutor(6) as pool:
        for name in pool.map(one, [(a, s) for a in ARMS for s in SEEDS]):
            print(name, flush=True)


def rows(path):
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            yield {k: v if k in ("biome", "outcome") else float(v) for k, v in r.items()}


def setting(r):
    if r["coast"] or r["lake"]:
        return "shore"
    if r["river"]:
        return "great" if r["flow"] >= 8 else "small"
    return "open" if r["biome"] in DRY else "forest"


def at(values, p):
    v = sorted(values)
    return round(v[min(len(v) - 1, int(p * len(v)))], 3) if v else None


def geography(communities):
    """{setting: {year: ...}}: who lives there, and what they brought in over the year before."""
    out = {}
    for name, _ in SETTINGS:
        for year in YEARS:
            here = [r for r in communities if r["year"] == year and setting(r) == name]
            if not here:
                continue
            made = {k: sum(r["made_" + k] for r in here) for k in FOODS}
            people = sum(r["population"] for r in here)
            out.setdefault(name, {})[year] = dict(
                communities=len(here), people=round(people), **{k: round(v, 1) for k, v in made.items()},
                offers={k: at([r["reach_" + k] for r in here], .5) for k in ("wild", "water", "herd")}, fed=at([r["fed"] for r in here], .5),
                stores=at([r["stores"] for r in here], .5), size=at([r["population"] for r in here], .5),
                moving=round(sum(r["population"] for r in here if r["home"] < VILLAGE and r["stay"] < .5) / people, 3),
                villages_without_fields=round(sum(r["population"] for r in here if r["home"] == VILLAGE and r["share"] == 0) / people, 3),
                herders=sum(r["way"] == 2 for r in here))
    return out


def seasons(path, land):
    """To year 300: how a year's food compares with what was eaten, and what winter brought in."""
    by = defaultdict(list)
    for r in rows(path):
        by[r["id"], int(r["season"]) // 4].append(r)
    seen = defaultdict(lambda: defaultdict(list))
    for (_, year), four in by.items():
        cell = land.get(four[0]["cell"])
        if len(four) < 4 or not cell or year < 1:
            continue
        s = seen[setting(cell)]
        used = max(sum(r["used"] for r in four), 1e-6)
        s["year"].append(sum(r[k] for r in four for k in FOODS) / used)
        s["stores"].append(min(r["stores"] / max(r["people"], 1) for r in four))
        s["hungry"].append(any(r["hunger"] > .06 for r in four))
        if four[0]["fields"] < .1:
            for i, r in enumerate(four):
                s[f"catch{i}"].append(sum(r[k] for k in ("fish", "wild", "herd")) / max(r["used"], 1e-6))
    return {name: dict(years=len(s["year"]), median=at(s["year"], .5), poor=at(s["year"], .05), short=round(sum(v < 1 for v in s["year"]) / len(s["year"]), 4),
                       lowest_stores=at(s["stores"], .5), lowest_stores_poor=at(s["stores"], .05), hungry=round(sum(s["hungry"]) / len(s["hungry"]), 4),
                       catch=[at(s[f"catch{i}"], .5) for i in range(4)]) for name, s in seen.items()}


def straits(land):
    """Shores of the home landmass from which another land of ten cells or more is within 130 and 230 km."""
    home = Counter(r["landmass"] for r in land.values() if r["lived_in"]).most_common(1)[0][0]
    near = [r for r in land.values() if r["landmass"] == home and r["coast"] and r["strait"] > 0 and r["strait_cells"] >= 10]
    return dict(within_130=sum(r["strait"] <= 130 for r in near), within_230=sum(r["strait"] <= 230 for r in near),
                nearest_km_from_home=min((r["km_home"] for r in near if r["strait"] <= 230), default=None))


def looks(path):
    out = {"all": 0, "went": 0, "content": 0, "nowhere": 0, "sea": 0, "sea_best": 0, "sea_went": 0, "remembered": 0}
    terms = defaultdict(list)
    for r in rows(path):
        out["all"] += 1
        out[r["outcome"]] = out.get(r["outcome"], 0) + 1
        out["remembered"] += r["best_resilience"] > .02
        out["sea"] += r["sea_cell"] >= 0
        out["sea_best"] += bool(r["best_sea"])
        out["sea_went"] += bool(r["best_sea"]) and r["outcome"] == "went"
        if r["sea_cell"] >= 0:
            for k in KINDS:
                terms["sea", KINDS[k]].append(r[k.replace("best", "sea")])
                terms["best", KINDS[k]].append(r[k])
            terms["sea", "there"].append(r["sea_there"])
            terms["best", "there"].append(r["best_there"])
    out["sea_terms"] = {side: {k: at(v, .5) for (s, k), v in terms.items() if s == side} for side in ("sea", "best")}
    return out


# Six kinds of community, each chosen by the same rule: of those that fit, the one that lived longest, then the lowest number.
STORIES = (
    ("shore", "A fishing village without fields", lambda c: setting(c[0]) == "shore" and c[-1]["home"] == VILLAGE and all(r["share"] == 0 for r in c if r["year"] <= 200)),
    ("river", "A village on a small river", lambda c: setting(c[0]) == "small" and any(r["home"] == VILLAGE for r in c)),
    ("forest", "An inland forest community", lambda c: setting(c[0]) == "forest"),
    ("herds", "People who came to live from herds", lambda c: any(r["way"] == 2 for r in c[len(c) // 2:]) and c[0]["way"] != 2),
    ("dry", "A community on dry land without a river", lambda c: setting(c[0]) == "open" and c[0]["biome"] != "Grassland"),
    ("round", "A camp that comes and goes", lambda c: sum(r["home"] < VILLAGE and r["stay"] < .5 for r in c) > .6 * len(c) and len({r["cell"] for r in c}) > 1),
)


def until(key):
    return 500 if key == "herds" else 300  # animals take centuries to tame


def stories(folder, arm):
    found = {}
    lives = {}
    for seed in SEEDS:
        by = defaultdict(list)
        for r in rows(folder / f"{arm}-s{seed}-communities.csv"):
            if r["year"] <= 500:
                by[r["id"]].append(r)
        lives[seed] = by
        for who, whole in by.items():
            for key, _, fits in STORIES:
                c = [r for r in whole if r["year"] <= until(key)]
                if len(c) >= 8 and fits(c):
                    rank = (len(c), -SEEDS.index(seed), -who)
                    if key not in found or rank > found[key][0]:
                        found[key] = (rank, seed, who)
    out = []
    for key, title, _ in STORIES:
        if key not in found:
            continue
        _, seed, who = found[key]
        c = [r for r in lives[seed][who] if r["year"] <= until(key)]
        weighed = [r for r in rows(folder / f"{arm}-s{seed}-looks.csv") if r["group"] == who and r["year"] <= until(key)]
        every = max(1, len(c) // 8)
        out.append(dict(
            key=key, title=title, seed=seed, group=int(who), setting=setting(c[0]), biome=c[0]["biome"], flow=c[0]["flow"], temp=c[0]["temp"],
            rain=c[0]["rain"], lat=c[0]["lat"], lon=c[0]["lon"],
            life=[dict(year=int(r["year"]), people=round(r["population"]), home=int(r["home"]), stay=r["stay"], way=int(r["way"]), fields=r["share"],
                       fed=r["fed"], stores=r["stores"], lean=r["lean"], cell=int(r["cell"]),
                       offers=[r["reach_wild"], r["reach_water"], r["reach_herd"]], food=[r["made_" + k] for k in FOODS])
                  for i, r in enumerate(c) if i % every == 0 or r is c[-1]],
            looks=[dict(year=r["year"], outcome=r["outcome"], here=r["here"], there=r["best_there"], days=r["best_days"], sure=r["best_sure"], sea=bool(r["best_sea"]),
                        places=int(r["places"]), poor=int(r["poor"]), score=r["best_score"], **{v: r[k] for k, v in KINDS.items()}) for r in weighed]))
    return out


def digest(folder):
    out = {"runs": {}}
    for arm in ARMS:
        everyone, one = [], {}
        for seed in SEEDS:
            land = {r["cell"]: r for r in rows(folder / f"{arm}-s{seed}-land.csv")}
            people = list(rows(folder / f"{arm}-s{seed}-communities.csv"))
            everyone += people
            near = [r for r in land.values() if r["km_home"] < 800]
            herders = [r["year"] for r in people if r["way"] == 2]
            one[seed] = dict(
                state=json.loads((folder / f"{arm}-s{seed}.json").read_text())["state_hash"],
                land={name: round(sum(setting(r) == name for r in near) / len(near), 3) for name, _ in SETTINGS},
                wild_crops=round(sum(r["wild_crop"] for r in near) / len(near), 3), wild_herds=round(sum(r["wild_herd"] for r in near) / len(near), 3),
                first_herders=min(herders, default=None), geography=geography(people), seasons=seasons(folder / f"{arm}-s{seed}-seasons.csv", land),
                straits=straits(land), looks=looks(folder / f"{arm}-s{seed}-looks.csv"))
        out["runs"][arm] = dict(seeds=one, geography=geography(everyone))
    out["stories"] = stories(folder, "refined")
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=["run", "digest"])
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", nargs="?", type=Path)
    parser.add_argument("--runner", type=Path, default=ROOT / "build/societas_research.exe")
    args = parser.parse_args()
    if args.action == "run":
        run(args.folder, args.runner)
    else:
        args.out.write_text(json.dumps(digest(args.folder), indent=1) + "\n", encoding="ascii", newline="\n")

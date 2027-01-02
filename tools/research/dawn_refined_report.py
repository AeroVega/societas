"""The report of the refined ecology of the Dawn of Peoples and of its confirmation (campaigns/dawn-8.txt): one
self-contained page, paired.csv and results.json, from checked and sealed lanes, and from the audit's digest
(dawn_audit.py) kept beside them as audit.json. Phase 7's own report stays as it was."""
import csv
import json

import dawn_audit as audit
import dawn_report as report
import dawn_study as study
import figures as f
import protocol
from dawn_report import Atlas, chart, esc, key, med, num, prose, section, spread

SAY = {"control": "The game now", "all": "Phase 7's model", "refined": "Refined ecology"}
PANEL = {"confirm": "Confirmation: twelve seeds nobody had seen", "refined-wide": "Wide panel: the 24 seeds Phase 7 was tested on", "refined-dev": "The six seeds it was made on"}
FOODS = (("fish", "Fish"), ("wild", "Hunted and gathered"), ("herd", "Herds"), ("grain", "Fields and gardens"))
COLOURS = ("t2", "t3", "t1", "t5")
# Tables of sentences from the sprint document wrap; the report's own keep their second column on one line.
NAMES = {k: n.replace("km3", "km³") for k, n in audit.SETTINGS}
WORDS = ".words td{white-space:normal!important;vertical-align:top;min-width:180px}"
HOMES = {1: "on the move", 2: "in a camp", 3: "in a village"}
MEASURES = (("Regions lived in before grain", "before_grain", ""), ("Regions held, year 200", "held_200", ""), ("Regions held, year 500", "held_500", ""),
            ("Year half of all food is grain", "grain_year", ""), ("People, year 200", "people_200", ""), ("People, year 500", "people_500", ""),
            ("Communities, year 200", "communities_200", ""), ("People in the median community, year 200", "size_200", ""),
            ("In villages without fields, year 200", "unfarmed_villages_200", "share"), ("People who move with the seasons, year 100", "mobile_100", "share"),
            ("People who move with the seasons, year 200", "mobile_200", "share"), ("Hungry, mean from year 100", "hunger_mean", "share"),
            ("Worst single year's loss", "worst_fall", "share"), ("Communities undone, of those founded", "undone", "share"), ("Practices, year 500", "practices_500", ""),
            ("Processor seconds", "cpu_s", ""))


def food(row):
    total = sum(row[k] for k, _ in FOODS)
    return {k: row[k] / total for k, _ in FOODS} if total else {}


def whole(v):
    return None if v is None else round(v)


def stacks(rows):
    parts = [(k, n, c) for (k, n), c in zip(FOODS, COLOURS)]
    return key([(c, n) for _, n, c in parts]) + f"<figure>{f.stack(rows, parts, left=270, row_h=26)}</figure>"


def verdicts(panels):
    rows = []
    for name, p in panels.items():
        for arm in reversed(p.arms[1:]):
            d = study.verdict(p.pairs[arm])
            m = d["medians"]
            rows.append([PANEL[name].split(":")[0], SAY[arm], ("passes" if d["passes"] else "does not pass") + ("" if name == "confirm" else " (not the test)"),
                         f'{d["signals"]} of {d["seeds"]}', f'{d["healthy"]} of {d["seeds"]}', d["collapse"], f'{m["before_grain"]:+.3g}', f'{m["held_200"]:+.3g}',
                         f'{m["held_500"]:+.3g}', f'{m["people_ratio"]:.2f}', f'{m["practices_500"]:+.3g}', f'{m["cpu_ratio"]:.2f}'])
    return f.table(["Panel", "Rules", "Declared rule", "Seeds with the signal", "Healthy seeds", "Collapses", "Regions before grain", "Held at 200", "Held at 500",
                    "People at 500, ×", "Practices at 500", "Processor time, ×"], rows, range(3, 12))


def confirmation(p):
    order = sorted(p.seeds, key=lambda s: p.pairs["refined"][s]["held_200"])
    out = [f"<h2>{PANEL['confirm']}</h2>", key((("control", SAY["control"]), ("refined", SAY["refined"]))), '<div class="wide">',
           report.dumbbells(p, "before_grain", "Regions lived in before grain", "refined"), report.dumbbells(p, "held_200", "Regions held for 20 years, at year 200", "refined"), "</div>",
           report.pair_table(p), "<h3>The least and the middle of them, on the map</h3>", report.MAP_KEY]
    for s in (order[0], order[len(order) // 2]):
        a, now = p.results["refined", s], p.results["control", s]
        atlas = Atlas([a, now], (300,))
        out.append(f'<h3>Seed {s}</h3><div class="strip">' + atlas.draw(now, 200, "The game now, year 200") + atlas.draw(a, 100, "Year 100", True)
                   + atlas.draw(a, 200, "Year 200", True) + atlas.draw(a, 300, "Year 300", True) + "</div>")
    return "".join(out)


def matched(panels, before):
    """The same seeds under Phase 7's model and the refined one: medians, and how many seeds went each way."""
    out = ["<h2>What the changes did, seed by seed</h2>", '<p class="soft">Each seed against itself under Phase 7\'s model. Medians over seeds; “up” and “down” count the seeds.</p>']
    for name, old in before.items():
        new = panels[name].values["refined"]
        rows = []
        for title, k, unit in MEASURES:
            pairs = [(old[s][k], new[s][k]) for s in new if old[s][k] is not None and new[s][k] is not None]
            rows.append([title, num(med([a for a, _ in pairs]), unit), num(med([b for _, b in pairs]), unit), sum(b > a for a, b in pairs), sum(b < a for a, b in pairs)])
        out += [f"<h3>{PANEL[name]}</h3>", f.table(["Median", SAY["all"], SAY["refined"], "Seeds up", "Seeds down"], rows, range(1, 5))]
    return "".join(out)


def geography(d):
    names = NAMES
    out = ["<h2>What they lived from, against where they lived</h2>",
           '<p class="soft">The food communities brought in over a year, by weight of need, on the six development seeds together. A community is placed by the water in its own cell '
           "(28 km across), then by what grows there. It also works the cells beside it, so inland people may fish a neighbouring river.</p>"]
    rows = []
    for k, n in NAMES.items():
        for arm in audit.ARMS:
            row = d["runs"][arm]["geography"].get(k, {}).get("200")
            if row:
                rows.append((f"{n.replace(' a year or more', '+')}: {'before' if arm == 'all' else 'refined'}", food(row)))
    out += ["<h3>Year 200, before and after the refinement</h3>", stacks(rows)]
    out += ["<h3>Through the centuries, refined</h3>", stacks([(f"{names[k].replace(' a year or more', '+')}, {y}", food(r)) for k, ys in d["runs"]["refined"]["geography"].items() for y, r in ys.items()])]
    rows = [[names[k], y, f'{r["communities"]:,}', num(r["people"]), num(r["size"]), num(r["offers"]["wild"]), num(r["offers"]["water"]), num(r["offers"]["herd"]), num(r["fed"]), num(r["stores"]),
             num(r["moving"], "share"), num(r["villages_without_fields"], "share"), r["herders"]] for k, ys in d["runs"]["refined"]["geography"].items() for y, r in ys.items()]
    return "".join(out) + "<details><summary>The same as numbers</summary>" + f.table(
        ["Where they live", "Year", "Communities", "People", "Median size", "Wild ground in reach feeds", "Water feeds", "Herds feed", "Food a head", "Stores, years", "Move with the seasons",
         "In villages without fields", "Herding communities"], rows, range(1, 13)) + "</details>"


def seasons(d):
    names, rows = NAMES, []
    for k, n in NAMES.items():
        for arm in audit.ARMS:
            got = [s["seasons"][k] for s in d["runs"][arm]["seeds"].values() if k in s["seasons"]]
            years = sum(g["years"] for g in got)
            if years:
                mean = lambda name: sum(g[name] * g["years"] for g in got) / years
                rows.append([names[k], "before" if arm == "all" else "refined", f"{years:,}", num(mean("median")), num(mean("poor")), num(mean("short"), "share"),
                             *(num(med([g["catch"][i] for g in got])) for i in range(4)), num(mean("lowest_stores")), num(mean("lowest_stores_poor")), num(mean("hungry"), "share")])
    return ("<h2>Seasons, stores and bad years</h2>" '<p class="soft">Every community and year to year 300. Food brought in is a share of what was eaten: 1 is just enough. “A poor year” is the worst in twenty. '
            "The four seasons count people with hardly any fields.</p>" + f.table(
                ["Where they live", "Model", "Years seen", "A usual year", "A poor year", "Years that fell short", "Spring", "Summer", "Autumn", "Winter", "Lowest stores of a year, in years of food", "in the worst of twenty",
                 "Years with hunger"], rows, range(2, 13)))


def herds_and_straits(d):
    rows = []
    for s in audit.SEEDS:
        a, b = (d["runs"][arm]["seeds"][str(s)] for arm in audit.ARMS)
        def share(one):
            here = [ys["500"] for ys in one["geography"].values() if "500" in ys]
            return sum(r["herd"] for r in here) / sum(sum(r[k] for k, _ in FOODS) for r in here)
        rows.append([s, num(b["land"]["open"], "share"), num(b["wild_herds"], "share"), whole(a["first_herders"]), whole(b["first_herders"]), num(share(a), "share"), num(share(b), "share")])
    out = ["<h2>Herds</h2>", '<p class="soft">Within 800 km of the first home. Animals have to be tamed over generations before anyone can live from them.</p>',
           f.table(["Seed", "Inland grass, scrub and dry land", "Land where herd animals live wild", "First herding community, before", "refined", "Herds in all food at year 500, before", "refined"], rows, range(1, 7))]
    rows = []
    for s in audit.SEEDS:
        v = d["runs"]["refined"]["seeds"][str(s)]
        t, l = v["straits"], v["looks"]
        rows.append([s, t["within_130"], t["within_230"], whole(t["nearest_km_from_home"]), f'{l["all"]:,}', l["sea"], l["sea_best"], l["sea_went"]])
    out += ["<h2>Water crossings</h2>", '<p class="soft">Places on the home shore from which another land, of ten or more habitable cells, is near; and the yearly looks for a new home that had a place over water in mind.</p>',
            f.table(["Seed", "Shores within 130 km of it", "Within 230 km", "Nearest such shore, km from home", "Looks", "with a place over water", "where it was the best", "and they went"], rows, range(1, 8))]
    v = d["runs"]["refined"]["seeds"]["3"]["looks"]["sea_terms"]
    terms = ("there", "pressure", "autonomy", "opportunity", "resilience", "exploration", "journey", "doubt", "attachment")
    said = ("Food a head expected", "For: short of food", "a place of their own", "better ground", "not all in one place", "to see beyond", "Against: the journey", "doubt", "what they had built")
    out += ["<h3>Seed 3: the best place over water against the best of all, at the same look</h3>", f.table(["Median", "Over water", "Best of all"], [[n, num(v["sea"].get(k)), num(v["best"].get(k))] for k, n in zip(terms, said)], (1, 2))]
    return "".join(out)


FOR = (("pressure", "short of food"), ("autonomy", "a place of their own"), ("opportunity", "better ground"), ("resilience", "not all in one place"), ("exploration", "to see beyond"))
AGAINST = (("journey", "the journey"), ("doubt", "doubt"), ("attachment", "what they had built"))


def history(t):
    """One community: its food through time, and what it decided and why."""
    rows = [(f'Year {l["year"]}: {l["people"]} people, {HOMES[l["home"]]}', dict(zip([k for k, _ in FOODS], (x / sum(l["food"]) for x in l["food"])))) for l in t["life"] if sum(l["food"]) > 0]
    told, last = [], None
    for l in t["looks"]:
        # Every leaving, and the first of each run of years that ended the same way.
        if l["outcome"] == "went" or l["outcome"] != last:
            weighed = lambda names: ", ".join(f"{n} {l[k]:.2f}" for k, n in sorted(names, key=lambda q: -l[q[0]]) if l[k] >= .02) or "nothing much"
            best = "none would feed them" if l["outcome"] == "nowhere" else f'{num(l["there"])}, {l["days"]:.0f} day{"" if round(l["days"]) == 1 else "s"} off' + (" over water" if l["sea"] else "")
            what = {"went": "Some left and founded another", "content": "Stayed: the reasons did not outweigh the costs", "nowhere": "Stayed: no free place would feed them"}[l["outcome"]]
            told.append([f'{l["year"]:.0f}', what, l["places"], num(l["here"]), best, "–" if l["outcome"] == "nowhere" else weighed(FOR), "–" if l["outcome"] == "nowhere" else weighed(AGAINST)])
        last = l["outcome"]
    where = NAMES[t["setting"]].lower() + (f', {num(t["flow"])} km³ a year' if t["setting"] in ("great", "small") else "")
    return (f'<h3>{esc(t["title"])}</h3><p class="soft">Seed {t["seed"]}, community {t["group"]}. {esc(t["biome"])}, {where}, {t["temp"]:.0f} °C, {t["rain"]:.0f} mm of rain. '
            f'It weighed leaving {len(t["looks"])} times by year {t["life"][-1]["year"]}.</p>' + stacks(rows)
            + f.table(["Year", "Outcome", "Places in mind", "Food a head here", "At the best place", "For leaving", "Against"], told, (0, 2, 3)))


def render(doc, panels, before, d):
    return "".join([
        '<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">',
        f'<title>Societas: Dawn of Peoples, refined</title><style>{report.STYLE}{WORDS}</style></head><body><p class="soft">Societas research station. An experiment: the game\'s own rules are unchanged.</p>',
        "<h1>Do the early centuries hold up when the ecology is put right?</h1>", f'<div class="answer">{prose(section(doc, "The refined ecology"))}</div>',
        "<h2>Against the rules declared before the runs</h2>", verdicts(panels), '<p class="soft">Medians over seeds of each seed against the game as it is now. Only the confirmation is a test.</p>',
        confirmation(panels["confirm"]), matched(panels, before), geography(d), seasons(d), herds_and_straits(d), "<h2>Six communities, and how they chose</h2>",
        '<p class="soft">From the refined runs of the development seeds. Each is the longest lived of its kind up to year 300 (500 for the herders), then the lowest number, so none was picked for its story. '
        "The numbers under “for” and “against” are what the model weighed; 0.55 in all makes some of them go.</p>", *(history(t) for t in d["stories"]),
        "<h2>What was looked into, changed and left alone</h2>", '<div class="words">', prose(section(doc, "What the audit found")), "</div>", "<h2>Limits</h2>", prose(section(doc, "Strengths and weaknesses")),
        "<h2>Evidence</h2>", report.provenance(panels, study.BUILD8),
        f"<details><summary>The declaration, as sealed in every manifest</summary><pre>{esc(panels['confirm'].lanes[0][1]['predeclared']['criteria'])}</pre></details>",
        f'<div id="tip"></div><script>{report.SCRIPT}</script></body></html>'])


def main():
    repeats = study.repeats("refined-guard", "refined-dev")
    panels = {name: report.Panel(name) for name in PANEL}
    d = protocol.read(study.ROOT8 / "audit.json")
    for arm in audit.ARMS:  # the audit's own runs are the campaign's
        for seed in audit.SEEDS:
            if d["runs"][arm]["seeds"][str(seed)]["state"] != panels["refined-dev"].values[arm][seed]["state"]:
                raise ValueError(f"the audit of {arm} {seed} is of another history")
    before = {"refined-wide": report.Panel("wide").values["all"], "refined-dev": panels["refined-dev"].values["all"]}
    pairs = [dict(panel=name, seed=s, arm=a, **p.values[a][s], **({"d_" + k if k in p.values[a][s] else k: " ".join(v) if isinstance(v, list) else v for k, v in p.pairs[a][s].items()}
                                                                    if a != "control" else {})) for name, p in panels.items() for s in p.seeds for a in p.arms]
    with (study.ROOT8 / "paired.csv").open("w", encoding="utf8", newline="") as fp:
        out = csv.DictWriter(fp, fieldnames=list(dict.fromkeys(k for row in pairs for k in row)))
        out.writeheader()
        out.writerows(pairs)
    judged = study.judge(tuple(PANEL))
    protocol.write_atomic(str(study.ROOT8 / "results.json"), dict(runner=study.BUILD8, guarded_repeats=repeats, judged=judged, runs=pairs))
    (study.ROOT8 / "report.html").write_text(render(report.DOC.read_text(encoding="utf8"), panels, before, d), encoding="utf8", newline="\n")
    print(json.dumps(judged, indent=1))


if __name__ == "__main__":
    main()

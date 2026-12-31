"""Self-contained Phase 5 report. Reads only declared and sealed station results."""
import csv
import json
from statistics import median

import figures as f
import gradual
import parameters
import protocol
import screening

SOURCES = ("grain", "wild", "fish", "herd")
ARMS = list(gradual.RATES)
COLOURS = ("#963c25", "#137553", "#286cb2", "#865698")


def values(result):
    samples = screening.flat_samples(result["metrics"])
    v = screening.measured(result, None)
    a = result["metrics"]["samples"][-1]["adoption"]
    v.update(a)
    stones = result["metrics"]["history"]["milestones"]
    for name in ("camp", "village", "herding"):
        v[name] = stones[name]
    for stage in ("gardens", "mixed", "settled_wild"):
        v["peak_" + stage] = max(s["adoption." + stage] / s["population.total"] for s in samples.values())
    v["peak_fields"] = max(share(s["adoption"], "fields") or 0 for s in result["metrics"]["samples"])
    v["peak_grain"] = max(share(s["adoption"], "grain") or 0 for s in result["metrics"]["samples"])
    v["food_head"] = sum(a[k] for k in SOURCES) / v["population_500"]
    v["peak_hunger"] = max(s["health.hunger.people_share"] for s in samples.values())
    v["mobile_people"] = v["mobile_200"] * samples[200]["population.total"]
    for year in (200, 500):
        s = samples[year]
        for name, path in (("fixed", "expansion.fixed.ever"), ("global", "expansion.inhabited.regions_ever"),
                           ("held", "established.now.regions"), ("opened", "established.ever.regions"),
                           ("lived", "established.ever.ever"), ("now", "expansion.inhabited.regions_now"),
                           ("people", "population.total")):
            v[name + str(year)] = s[path]
        v["coverage" + str(year)] = v["global" + str(year)] / s["expansion.global.regions"]
    s = samples[500]
    for key in SOURCES:
        v[key + "_share"] = share(a, key)
    v.update(labour=share(a, "fields"), density=v["people500"] * 1000 / s["expansion.global.habitable_km2"],
             growth=v["people500"] / samples[0]["population.total"], hungry=s["health.hunger.people_share"],
             copper=s.get("supply.copper.facts.bed_km_median"), iron=s.get("supply.iron.facts.bed_km_median"),
             p90=s.get("subsistence.sizes.p90"), wall=result["duration_s"], temp=result["resources"]["max_temperature_c"],
             fixed_total=s["expansion.fixed.regions"], globe=s["expansion.global.regions"])
    return v


def share(a, key):
    total = sum(a[k] for k in (("fields", "other") if key == "fields" else SOURCES))
    return a[key] / total if total else None


def paired(v, c):
    ratio = v["people500"] / c["people500"]
    event = v["majority"] is not None and c["majority"] is not None
    delay = v["majority"] - c["majority"] if event else None
    gain = v["global_at_half"] - c["global_at_half"] if event else None
    flags = [k for k, fail in (("collapse", ratio < .25), ("population", not .5 <= ratio <= 2),
                               ("mobile", v["mobile_200"] < .5 * c["mobile_200"]),
                               ("hunger", v["hungry"] > c["hungry"] + .05),
                               ("cost", v["cpu_s"] > 2 * c["cpu_s"])) if fail]
    return dict(delay=delay, at_half=gain, signal=event and delay >= 25 and gain >= 2,
                gain200=v["global200"] - c["global200"], gain500=v["global500"] - c["global500"],
                ratio=ratio, flags=", ".join(flags))


def same(a, b):
    keys = (*screening.OUTCOME_MEASURES, "majority", "partial", "global_at_half", "fixed_at_half",
            "labour", "mixed_years", "mobile_years", *(k + "_share" for k in SOURCES))
    for seed, v in a.items():
        for k in keys:
            x, y = v[k], b[seed][k]
            fraction = k.endswith("_share") or k == "labour" or (k in screening.MEASURES and screening.MEASURES[k][1] == "share")
            if x != y and (x is None or y is None or abs(x - y) > (.0005 if fraction else 0)):
                return False
    return True


def judge(panels):
    screen = panels["screen"]
    decisions, reps = [], ["control"]
    for arm in ARMS[1:]:
        pairs = {stage: [paired(v, p["control"][seed]) for seed, v in p[arm].items()] for stage, p in panels.items()}
        rep = next((name for name in reps if same(screen[arm], screen[name])), None)
        if rep is None:
            reps.append(arm)
        signal = sum(v["signal"] for v in pairs["screen"])
        gain = median(v["gain500"] for v in pairs["screen"])
        healthy = sum(not v["flags"] for v in pairs["screen"])
        collapse = any("collapse" in v["flags"] for group in pairs.values() for v in group)
        passed = signal >= 4 and gain > 0 and healthy >= 5 and not collapse and not rep
        decisions.append([arm, rep or "distinct", signal, gain, healthy, "yes" if collapse else "no",
                          "advance" if passed else "stop"])
    return decisions


def load():
    seen, evidence, panels, pairs = set(), {}, {}, []
    for stage in gradual.PANELS:
        c, rows = gradual.checked(stage, seen)
        evidence[stage] = c, rows
        if stage == "guard":
            continue
        p = panels[stage] = {name: {} for name in ARMS}
        for row in rows:
            arm, r = row["arm"], row["result"]
            seed = r["seed"]
            v = p[arm][seed] = values(r)
            pairs.append(dict(stage=stage, arm=arm, seed=seed, **paired(v, p["control"][seed]), **v))
    guard = evidence["guard"][1][0]["result"]["metrics"]
    if guard != evidence["screen"][1][0]["result"]["metrics"]:
        raise ValueError("guarded repeat differs")
    return evidence, panels, pairs


def export(pairs):
    with (gradual.ROOT / "paired.csv").open("w", encoding="utf8", newline="") as fp:
        writer = csv.DictWriter(fp, fieldnames=list(pairs[0]))
        writer.writeheader()
        writer.writerows(pairs)

STYLE = """
*{box-sizing:border-box}body{font:16px/1.55 system-ui;background:#f8f6f0;color:#1e3436;margin:auto;max-width:1250px;padding:4vw}
h1,h2{font:normal 2.25rem/1.08 Georgia;color:#173d38;margin:1.25em 0 .5em}h1{font-size:clamp(3rem,6vw,5.4rem);max-width:19ch}
h3{margin:1.8em 0 .4em}p,pre{max-width:82ch}small,b,summary{color:#21645a}summary{cursor:pointer;font-weight:bold}
header{border-top:5px solid #215b54;padding-top:1rem}header p{font-size:1.23rem}section{border-bottom:1px solid #bdc8bd;padding:0 0 2rem}
.scroll{overflow:auto;margin-bottom:1.2rem}table{font-size:.84rem;border-collapse:collapse;font-variant-numeric:tabular-nums;width:100%}
th,td{padding:.44rem .6rem;text-align:right;white-space:nowrap;border-bottom:1px solid #d4dbd4}
th{background:#e5ebe4}th:first-child,td:first-child{text-align:left}tbody tr:hover{background:#ffe7b8}
.grid{stroke:#ccd5cb}.axis{stroke:#647770}text{fill:#405956;font-size:12px}
.panels{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,420px),1fr));gap:1rem}
figure{margin:0;background:#fff;padding:1rem}svg{width:100%;display:block}figcaption{font-weight:650}
pre{white-space:pre-wrap;word-break:break-word;font:inherit}code{overflow-wrap:anywhere}details{margin:1rem 0}
@media print{body{padding:0}figure,tr{break-inside:avoid}.scroll{overflow:visible}table{font-size:8pt}td,th{padding:2px}}
"""


def chart(title, tracks, high=1):
    x = f.Axis(0, 500, 54, 490)
    y = f.Axis(0, high, 205, 18)
    body = f.frame(x, y, 520, 250, "share" if high == 1 else "")
    legend = []
    for (name, pts), color in zip(tracks.items(), COLOURS):
        legend.append(f'<span style="color:{color}">━ {f.esc(name)}</span>')
        path = " ".join(f"{x(t):.1f},{y(v):.1f}" for t, v in pts if v is not None)
        body.append(f'<polyline fill="none" stroke="{color}" stroke-width="2.5" points="{path}"/>')
        for t, v in pts:
            if v is not None:
                body.append(f'<circle cx="{x(t):.1f}" cy="{y(v):.1f}" r="2.3" fill="{color}">'
                            f'<title>{f.esc(name)} · year {t} · {v:.4g}</title></circle>')
    return f'<figure><figcaption>{title}</figcaption>{f.svg(520, 250, body, label=title)}{" &nbsp; ".join(legend)}</figure>'


def timelines(rows):
    groups = {arm: [screening.flat_samples(r["result"]["metrics"]) for r in rows if r["arm"] == arm] for arm in ARMS}

    def track(arm, key):
        def measure(s):
            if key in ("label", "mobile"):
                return screening.TRACKS["farming" if key == "label" else key][2](s)
            return share({k: s["adoption." + k] for k in (*SOURCES, "fields", "other")}, key)
        return [(y, median(measure(s[y]) for s in groups[arm])) for y in range(25, 501, 25)]

    body = [chart(title, {arm: track(arm, key) for arm in ARMS}) for title, key in
            (("Grain share of local food", "grain"), ("Field share of assigned labour", "fields"),
             ("Population labelled farming", "label"), ("Bands and camps", "mobile"))]
    for arm in ARMS:
        body.append(chart("Food sources · " + arm, {key: track(arm, key) for key in SOURCES}))
    return '<div class="panels">' + "".join(body) + "</div>"


def maps(rows):
    parts = []
    for row in rows:
        r = row["result"]
        title = f'Seed {r["seed"]} · {row["arm"]}'
        land, dots = [[], []], []
        for lat, lon, reach, counts, first, *_ in r["metrics"]["history"]["regions"]:
            if not counts:
                continue
            x, y = 260 + 1.4 * lon, 132 - 1.4 * lat
            land[int(reach >= 2)].append(f"M{x:.1f} {y:.1f}h.01")
            if first is not None:
                color = "#b74923" if first <= 200 else "#006d74"
                dots.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3.1" fill="{color}"><title>Year {first}</title></circle>')
        base = [f'<path d="{"".join(points)}" stroke="{shade}" stroke-linecap="round" stroke-width="3.3"/>'
                for points, shade in zip(land, ("#adbbb2", "#dde2de"))]
        parts.append(f'<figure><figcaption>{title} · {len(dots)} regions</figcaption>{f.svg(520, 264, base + dots, label=title)}</figure>')
    return '<div class="panels">' + "".join(parts) + '</div>'


def fmt(v):
    return "—" if v is None else f"{v:,.3g}" if isinstance(v, float) and v != int(v) else f"{v:,.0f}"


def distribution(panel, keys):
    def cell(group, key):
        nums = [v[key] for v in group.values() if v[key] is not None]
        if not nums:
            return "—"
        return f"{fmt(median(nums))}  [{fmt(min(nums))} – {fmt(max(nums))}]" + (f" n={len(nums)}" if len(nums) < len(group) else "")
    return f.table(["Measure", *ARMS], [[label, *(cell(panel[a], k) for a in ARMS)] for k, label in keys])


def panel_page(stage, rows, p, pairs):
    text = ["<section><h2>" + ("Tachi · Level 6 screen" if stage == "screen" else "Laconia · Level 8 pilot") + "</h2>",
            "<h3>Annual milestones and paired differences</h3><p>C means no crossing by year 500. A dash means no comparison. "
            "Land columns count qualifying regions ever lived in. Δ is treatment less its own seed control.</p>"]
    data = [v for v in pairs if v["stage"] == stage]
    text.append(f.table(["Seed", "Arm", "Plots", "10% grain", "50% grain", "50% label", "Fixed at ½", "Global at ½",
                         "Δ year", "Δ land at ½", "Δ 200", "Δ 500", "Pop ×", "Flags"],
                        [[v["seed"], v["arm"], *(v[k] if v[k] is not None else "C" for k in
                                                 ("first", "partial", "majority", "half_farm")),
                          *(v[k] for k in ("fixed_at_half", "global_at_half", "delay", "at_half", "gain200", "gain500")),
                          f'{v["ratio"]:.3f}', v["flags"] or "—"] for v in data]))
    text += ["<h3>From plots to dependence</h3><p>Seed medians every 25 years, starting in year 25. "
             "Hover over points for values. Separate medians can sum to more or less than one.</p>", timelines(rows),
             "<h3>How far people got</h3><p>Median [minimum – maximum]. All shares run from zero to one. "
             "Fixed reach starts at the homeland and crosses straits up to 100 km. Established reach adds land opened "
             "by permanent settlements. Global habitation counts visits by mobile groups too.</p>"]
    keys = [("fixed_total", "Fixed denominator"), ("globe", "Global denominator")]
    for year in ("200", "500"):
        keys.extend((k + year, label + " · " + year) for k, label in
                    (("fixed", "Fixed ever inhabited"), ("held", "Established frontier now"), ("opened", "Established frontier ever"),
                     ("lived", "Ever inhabited inside that frontier"), ("global", "Global ever inhabited"),
                     ("coverage", "Global share ever inhabited"), ("now", "Global inhabited now"), ("people", "Population")))
        keys.append(("reach_" + year, "Fixed share ever inhabited · " + year))
    text += [distribution(p, keys), "<h3>Control and treatments on the same land</h3>"
             "<p>Each dot is a qualifying region. Dark grey lies within fixed reach. Rust marks first habitation by year 200, "
             "teal by year 500 after 200. Points can overlap at this scale.</p>",
             "<details open><summary>All paired maps</summary>", maps(rows), "</details>",
             "<h3>Livelihood, health and cost</h3><p>Year 500 unless marked. Peaks use 25-year samples. First events use annual readings. Years sum each year’s population share. "
             "Density uses all habitable land. Unlikeness compares practices used by pairs of peoples. "
             "Distances are medians across settlements. Dashes mean unavailable.</p>"]
    text.append(distribution(p, [
        ("camp", "First camp · year"), ("village", "First village · year"), ("herding", "First herding · year"),
        ("peak_settled_wild", "Peak settled without plots share"), ("peak_gardens", "Peak small plot share"),
        ("peak_mixed", "Peak mixed share"), ("peak_fields", "Peak field labour share"), ("peak_grain", "Peak grain share"),
        ("mobile_people", "Mobile people · 200"), ("mobile_years", "Mobile years"), ("mixed_years", "Mixed years"), ("mobile_200", "Mobile share · 200"),
        ("mobile_500", "Mobile share"), ("gardens", "People at small plots"), ("mixed", "People at mixed places"),
        ("settled_wild", "Settled without plots"), ("labour", "Field labour share"),
        *((k + "_share", k.title() + " food share") for k in SOURCES),
        ("growth", "Population × founding"), ("density", "People / 1,000 km²"), ("hungry", "Hungry share"),
        ("food_head", "Local rations per head"), ("peak_hunger", "Peak hungry share"),
        ("hunger", "Mean hungry share · 100–500"), ("worst_fall", "Worst annual loss share"),
        ("villages_500", "Settled places"), ("size_median_500", "Median size"), ("p90", "90th percentile size"),
        ("largest_share_500", "Largest share"), ("peoples_500", "Peoples"), ("unlike_500", "Unlikeness"),
        ("copper", "Copper bed km"), ("iron", "Iron bed km"), ("wall", "Worker wall seconds"),
        ("cpu_s", "CPU seconds"), ("memory_mb", "Peak MB"), ("temp", "Peak °C")]))
    return "".join(text) + "</section>"

def reference(stage, rows):
    """Match every control hash to the earlier sealed run on the same system and grid."""
    import campaign
    st = campaign.Station(gradual.ROOT.parent)
    cid = "screen-1" if stage == "screen" else "full-1"
    c = st.campaign(cid)
    if not (gradual.ROOT.parent / "campaigns" / cid / "seal.json").is_file() or st.verify(c)[1]:
        raise campaign.Refused("invalid historical control")
    old = {r["unit"]["seed"]: r["result"] for r in st.rows(c) if r["arm"] == "control"}
    matched = total = 0
    for row in rows:
        if row["arm"] != "control":
            continue
        r = row["result"]
        prior = old[r["seed"]]
        if prior["config"] != r["config"] or prior["build"]["platform"] != r["build"]["platform"]:
            raise campaign.Refused("wrong reference platform or resolution")
        hashes = dict(zip((s["year"] for s in prior["metrics"]["samples"]), prior["metrics"]["state_hashes"]))
        for sample, h in zip(r["metrics"]["samples"], r["metrics"]["state_hashes"]):
            if sample["year"] in hashes:
                total += 1
                matched += hashes[sample["year"]] == h
    return f"{matched}/{total} against {cid}"


def provenance(evidence):
    data, builds, units, clocks = [], [], [], {}
    for stage, (c, rows) in evidence.items():
        worker, level, _ = gradual.PANELS[stage]
        log = gradual.ROOT / worker / "campaigns" / c["campaign_id"] / "log.jsonl"
        entries = [json.loads(line) for line in log.read_text(encoding="utf8").splitlines()]
        dispatch, = [e for e in entries if e["event"] == "dispatch"]
        clocks[stage] = (dispatch["start"], dispatch["end"])
        elapsed = dispatch["end"] - dispatch["start"]
        wall = sum(row["result"]["duration_s"] for row in rows)
        cpu = sum(row["result"]["resources"]["cpu_s"] for row in rows)
        years = sum(row["result"]["progress_years"] for row in rows)
        data.append([stage, worker, level, len(rows), years, f"{elapsed:.1f}", f"{wall:.1f}", f"{cpu:.1f}", f"{years/elapsed:.1f}",
                     "repeat verified" if stage == "guard" else reference(stage, rows)])
        b = c["build"]
        builds.append([c["campaign_id"], protocol.digest(c), b["platform"], b["compiler"], b["files"]["societas_research"], b["source"]])
        for row in rows:
            r = row["result"]
            res = r["resources"]
            units.append([r["work_unit_id"], r["progress_years"], r["duration_s"], res["cpu_s"], res["peak_memory_mb"],
                          res["max_temperature_c"], r["metrics"]["state_hash"], r["checksum"]])
    overlap = min(clocks["screen"][1], clocks["pilot"][1]) - max(clocks["screen"][0], clocks["pilot"][0])
    if overlap <= 0:
        raise ValueError("dispatches did not overlap")
    ref = protocol.read(gradual.ROOT / "reference.json")
    if ref["old"] != ref["new"] or ref["reference"] != gradual.BASE or len(ref["old"]) != 21:
        raise ValueError("reference hashes disagree")
    hottest = max(row["result"]["resources"]["max_temperature_c"] for row in evidence["screen"][1])
    return ("<section><h2>Coverage and provenance</h2><p>All jobs finished through year 500. Tachi ran two threads under one CPU of quota, 1 GiB of RAM, "
            f"zero swap and a 120-second limit. Its five sensors peaked at {hottest:g} °C under the 80 °C cutoff. "
            "Turbo stayed disabled and Folding@home was inactive at the checks. Laconia used two threads, 4 GiB "
            "and a 900-second limit without the thermal guard. The screen's first post-run design check refused "
            "edited punctuation. All three sealed declarations matched the original commit on recheck. The guard is a separate "
            "control repeat, excluded from estimates. Wall totals sum each worker’s work units and exclude dispatch gaps. "
            f"The two panels overlapped for {overlap:.1f} seconds. Throughput is measured world-years per elapsed dispatch second. "
            "CPU is processor time. "
            "Platform and grid change together, so these panels cannot isolate either effect.</p>"
            + f.table(["Stage", "Worker", "Level", "Jobs", "Years", "Elapsed s", "Wall s", "CPU s", "Years/s", "Control hashes"], data)
            + f"<p>Runner source <code>{gradual.BUILD}</code>. On Laconia, a separate no-override check against "
              f"<code>{gradual.BASE}</code> matched all 21 checkpoints on seed 1 at Level 6. The moderate repeat "
              "also matched on all hashes and samples. The hash omits transient research state.</p>"
            + f.table(["Campaign", "Manifest SHA-256", "Platform", "Compiler", "Runner SHA-256", "Source"], builds)
            + "<details><summary>Work units and result checksums</summary>"
            + f.table(["Unit", "Years", "Wall s", "CPU s", "MB", "°C", "State", "SHA-256"], units) + "</details></section>")


def render(evidence, panels, pairs, finding):
    decisions = judge(panels)
    params = parameters.inventory(gradual.BUILD, gradual.HERE.parents[1])
    doc = (gradual.HERE.parents[1] / "docs/sprints/gradual-agriculture.md").read_text(encoding="utf8")
    mechanism = doc.split("## Mechanism")[1].split("## Level 8 pilot")[0]
    page = ['<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">',
            "<title>Societas · Gradual agriculture</title><style>", STYLE, "</style><body><header>",
            "<small>SOCIETAS &nbsp; / &nbsp; RESEARCH CAMPAIGN REPORT &nbsp; / &nbsp; PHASE 5</small>",
            "<h1>Where did people live before grain fed them?</h1>", "".join(f"<p>{f.esc(s)}</p>" for s in finding.split("\n\n")) + "</header>",
            "<section><h2>Decision against the declaration</h2>",
            "<p>Count a signal when half of locally produced food first comes from grain at least 25 years later "
            "and people have lived in at least two more regions by then. Both events must be observed. "
            "Advance only with four signals, positive median paired gain by 500, five healthy pairs and no collapse "
            "on either panel. Every arm keeps the original migration and sowing thresholds.</p>",
            f.table(["Arm", "Outcome", "Signals / 6", "Median Δ 500", "Healthy / 6", "Any collapse", "Decision"], decisions),
            "<details><summary>Predeclared criteria and limits</summary><pre>",
            f.esc(doc.split("The [original declaration]")[0].strip()), "</pre></details></section>",
            provenance(evidence)]
    for stage, p in panels.items():
        page.append(panel_page(stage, evidence[stage][1], p, pairs))
    page += ["<h2>Mechanism and parameters</h2><p>The control has no plot rate. Slow, moderate and fast allow up to "
             "0.1, 0.5 and 2 percentage points of additional food labour per year. All use 1.45 for sowing and 1.0 "
             "for migration. The inventory below comes from the simulation commit.</p><pre>", f.esc(mechanism.strip()), "</pre>",
             f.table(["Parameter", "Value", "Unit", "Effect", "Source"],
                     [[p["name"], p["value"], p["unit"], p["affects"], f'{p["file"]}:{p["line"]}'] for p in params]),
             "</body></html>"]
    return "".join(page)


def main():
    evidence, panels, pairs = load()
    export(pairs)
    decisions = judge(panels)
    print(decisions)
    doc = (gradual.HERE.parents[1] / "docs/sprints/gradual-agriculture.md").read_text(encoding="utf8")
    finding = doc.split("## Findings")[1].split("## ")[0].strip()
    report = render(evidence, panels, pairs, finding)
    (gradual.ROOT / "report.html").write_text(report, encoding="utf8", newline="\n")


if __name__ == "__main__":
    main()

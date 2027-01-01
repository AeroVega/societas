"""Checks the game's technology web and writes it out as C++ tables.

SConstruct calls write() at every build, so a web with a mistake in it fails the build and never
reaches a player. By hand: py -3.12 tools/webgen.py (checks, and writes build/gen/societas_web.inc).
The file's format is explained at the top of sim/core/data/technology.toml.
"""

import pathlib
import re
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parent.parent
WEB = ROOT / "sim" / "core" / "data" / "technology.toml"
OUT = ROOT / "build" / "gen" / "societas_web.inc"
CARRY = ["sight", "taught", "kept"]
LACK = {"land": "Land", "material": "Material", "accord": "Accord", "hands": "Hands"}
ENTRY = {"id", "name", "short", "does", "grade", "carry", "hands", "saves", "works", "roams", "needs", "routes", "gives", "uses", "asks",
         "verb", "works_name", "fits", "said", "lapse"}
MOST = {"needs": 4, "routes": 4, "push": 4, "uses": 4, "asks": 4, "gives": 4, "alternatives": 4}   # culture_web.h
# Voices never address the player or speak of gods or prayer (chronicles_test.cpp).
FORBIDDEN_SAID = {"you", "your", "god", "gods", "pray", "prayed", "prayer", "worship", "lord", "spirit", "spirits"}


def camel(name):
    return "".join(p.capitalize() for p in name.split("_"))


def quote(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def problems(web):
    """Everything wrong with the web, in words."""
    bad = []
    ids = [e.get("id", "?") for e in web["entry"]]
    if len(set(ids)) != len(ids):
        bad.append("two entries share an id")
    if len(ids) > 255:
        bad.append("more than 255 entries: an annal holds its practice in one byte, 255 for none")

    def need(where, text):
        for t in text.split("|"):
            name, _, level = t.partition(">=")
            if level:
                if name not in web["means"]:
                    bad.append(f"{where}: unknown means {name}")
                elif not 0 < float(level) <= 1:
                    bad.append(f"{where}: {t} is out of range")
            elif name not in ids:
                bad.append(f"{where}: unknown need {name}")

    for e in web["entry"]:
        where = e.get("id", "?")
        bad += [f"{where}: unknown field {k}" for k in e if k not in ENTRY]
        bad += [f"{where}: no {k}" for k in ("id", "name", "short", "does", "grade", "carry", "hands", "routes", "uses", "verb",
                                            "works_name", "fits", "lapse") if k not in e]
        if bad:
            continue
        if not 0 <= e["grade"] < len(web["years"]) or e["carry"] not in CARRY or e["hands"] <= 0:
            bad.append(f"{where}: bad grade, carry or hands")
        if not 0 <= e.get("saves", 0) <= 0.5:
            bad.append(f"{where}: bad saves")
        for n in e.get("needs", []):
            need(where, n)
        for r in e["routes"]:
            if not r.get("push") or not r.get("by"):
                bad.append(f"{where}: a route needs `by` and `push`")
            for n in r.get("needs", []):
                need(where, n)
        used = [s for r in e["routes"] for s in r.get("push", {})] + list(e["uses"]) + e.get("asks", [])
        bad += [f"{where}: unknown signal {s}" for s in used if s not in web["signals"]]
        bad += [f"{where}: unknown means {m}" for m in e.get("gives", {}) if m not in web["means"]]
        bad += [f"{where}: unknown reason {k}" for k in e["lapse"] if k not in LACK]
        lists = [(e.get("needs", []), "needs"), (e["routes"], "routes"), (e["uses"], "uses"), (e.get("asks", []), "asks"),
                 (e.get("gives", {}), "gives")]
        lists += [(r.get("push", {}), "push") for r in e["routes"]] + [(r.get("needs", []), "needs") for r in e["routes"]]
        lists += [(n.split("|"), "alternatives") for n in e.get("needs", []) + [n for r in e["routes"] for n in r.get("needs", [])]]
        bad += [f"{where}: more than {MOST[k]} {k}" for part, k in lists if len(part) > MOST[k]]
        # Every reason a village could stop for needs its words.
        lacks = {web["signals"][s]["lack"] for s in list(e["uses"]) + e.get("asks", []) if s in web["signals"]} | {"hands"}
        bad += [f"{where}: no words for lapsing for want of {k}" for k in sorted(lacks - set(e["lapse"]))]
        bad += [f"{where}: `said` uses '{w}' (voices never address anyone or speak of gods)"
                for w in sorted(set(re.findall(r"[a-z]+", e.get("said", "").lower())) & FORBIDDEN_SAID)]
    for name, s in web["signals"].items():
        if s.get("lack") not in LACK or not s.get("words"):
            bad.append(f"signal {name}: needs `lack` and `words`")
    if set(web["hops"]) != set(CARRY) or min(web["hops"].values()) <= 0 or min(web["years"]) <= 0:
        bad.append("bad hops or years")
    if bad:
        return bad
    # Everything can be reached, whatever the land: nothing waits on itself.
    known, means, grew = set(), {}, True

    def met(text):
        return any(means.get(t.split(">=")[0], 0) >= float(t.split(">=")[1]) if ">=" in t else t in known for t in text.split("|"))

    while grew:
        grew = False
        for e in web["entry"]:
            if e["id"] not in known and all(map(met, e.get("needs", []))) and any(all(map(met, r.get("needs", []))) for r in e["routes"]):
                known.add(e["id"])
                for m, v in e.get("gives", {}).items():
                    means[m] = max(means.get(m, 0), v)
                grew = True
    return [f"{i}: nothing leads to it" for i in ids if i not in known]


def tables(web):
    ids = [e["id"] for e in web["entry"]]
    signals, means = list(web["signals"]), list(web["means"])

    def needs(items):
        out = []
        for text in items:
            alts = []
            for t in text.split("|"):
                name, _, level = t.partition(">=")
                alts.append(f"{{{means.index(name)}, {float(level)}f}}" if level else f"{{{-1 - ids.index(name)}, 0.0f}}")
            out.append(f"{{{len(alts)}, {{{', '.join(alts)}}}}}")
        return f"{len(out)}, {{{', '.join(out)}}}"

    def weights(d, order):
        return f"{len(d)}, {{{', '.join(f'{{{order.index(k)}, {float(v)}f}}' for k, v in d.items())}}}"

    o = ["// Written by tools/webgen.py from sim/core/data/technology.toml. Do not edit.",
         f"constexpr int kEntries = {len(ids)};", f"constexpr int kSignals = {len(signals)};", f"constexpr int kMeans = {len(means)};",
         "enum class Signal : int { " + ", ".join(camel(s) for s in signals) + " };",
         "constexpr double kGradeYears[] = {" + ", ".join(str(float(y)) for y in web["years"]) + "};",
         "constexpr double kHopYears[] = {" + ", ".join(str(float(web["hops"][c])) for c in CARRY) + "};",
         "const SignalInfo kSignalInfo[] = {"]
    o += [f"    {{Against::{LACK[s['lack']]}, {quote(s['words'])}}}," for s in web["signals"].values()]
    o += ["};", "const char *const kMeansWords[] = {" + ", ".join(quote(w) for w in web["means"].values()) + "};", "const Entry kWeb[] = {"]
    for e in web["entry"]:
        routes = ",\n         ".join(f"{{{quote(r['by'])}, {needs(r.get('needs', []))}, {weights(r['push'], signals)}}}" for r in e["routes"])
        lapse = ", ".join(quote(e["lapse"].get(k, "")) for k in LACK)
        o.append(f"    {{{quote(e['id'])}, {quote(e['name'])}, {quote(e['short'])},\n     {quote(e['does'])},\n     {quote(e['verb'])}, "
                 f"{quote(e['works_name'])}, {quote(e['fits'])},\n     {quote(e.get('said', ''))},\n     {{{lapse}}},\n     {e['grade']}, "
                 f"{CARRY.index(e['carry'])}, {float(e['hands'])}f, {float(e.get('saves', 0))}f, {'true' if e.get('works') else 'false'}, {'true' if e.get('roams') else 'false'},\n     {needs(e.get('needs', []))},\n     "
                 f"{len(e['routes'])}, {{{routes}}},\n     {weights(e.get('gives', {}), means)},\n     {weights(e['uses'], signals)},\n     "
                 f"{len(e.get('asks', []))}, {{{', '.join(str(signals.index(s)) for s in e.get('asks', []))}}}}},")
    return "\n".join(o + ["};", ""])


def write():
    """Writes the tables if they changed (an unchanged build stays a no-op). Returns what is wrong, if anything is."""
    web = tomllib.loads(WEB.read_text(encoding="utf-8"))
    bad = problems(web)
    if bad:
        return bad
    text = tables(web)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    if not OUT.exists() or OUT.read_text(encoding="utf-8") != text:
        OUT.write_text(text, encoding="utf-8", newline="\n")
    return []


if __name__ == "__main__":
    wrong = write()
    print("\n".join(wrong) if wrong else f"sound: {OUT.relative_to(ROOT)}")
    sys.exit(1 if wrong else 0)

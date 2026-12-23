"""How settlements are spread over the land, from the surveys tools/settlement-shots.ps1 writes.

    py -3.12 tools/settlement-spread.py <sites.json> [<sites.json> ...] [--json out.json]

For each world, for both the drawn sites and the simulation's own cell centres:
  - the nearest-neighbour distances: median, the share in the busiest 10 km band, and the
    coefficient of variation (a perfect lattice is 0, points thrown at random about 0.52,
    clustered places higher);
  - psi6, the six-fold bond order over each place's six nearest neighbours (1 for a hexagonal
    lattice, about 0.38 for points thrown at random);
  - density by the kind of land, and how far places lie from the nearest river.

These describe a world; none is a pass mark.
"""
import json
import math
import sys

import numpy as np

BIOMES = {0: "ocean", 3: "tundra", 4: "boreal", 5: "cold desert", 6: "dry shrub", 7: "steppe", 8: "temperate forest",
          9: "temperate rainforest", 10: "hot desert", 11: "shrubland", 12: "savanna", 13: "seasonal forest", 14: "rainforest"}


def neighbours(points, k):
    """The k nearest neighbours of each unit vector: indices and chord lengths, in blocks to bound memory."""
    n = len(points)
    index = np.empty((n, k), dtype=np.int32)
    chord = np.empty((n, k))
    for start in range(0, n, 1024):
        dots = points[start:start + 1024] @ points.T
        dots[np.arange(dots.shape[0]), np.arange(start, start + dots.shape[0])] = -2.0
        near = np.argpartition(-dots, k, axis=1)[:, :k]
        d = np.take_along_axis(dots, near, axis=1)
        order = np.argsort(-d, axis=1)
        index[start:start + 1024] = np.take_along_axis(near, order, axis=1)
        chord[start:start + 1024] = np.sqrt(np.maximum(0.0, 2.0 - 2.0 * np.take_along_axis(d, order, axis=1)))
    return index, chord


def psi6(points, index):
    """Mean magnitude of the six-fold bond order over each place's six nearest neighbours."""
    up = points
    ref = np.where(np.abs(up[:, 1:2]) < 0.9, np.array([[0.0, 1.0, 0.0]]), np.array([[1.0, 0.0, 0.0]]))
    east = np.cross(ref, up)
    east /= np.linalg.norm(east, axis=1, keepdims=True)
    north = np.cross(up, east)
    total = np.zeros(len(points), dtype=complex)
    for j in range(6):
        d = points[index[:, j]] - up
        total += np.exp(6j * np.arctan2((d * north).sum(1), (d * east).sum(1)))
    return float(np.abs(total / 6.0).mean())


def spread(points, radius_km):
    points = points / np.linalg.norm(points, axis=1, keepdims=True)
    index, chord = neighbours(points, 6)
    d = 2.0 * np.arcsin(np.minimum(1.0, chord[:, 0] / 2.0)) * radius_km
    hist, edges = np.histogram(d, bins=np.arange(0.0, max(d.max(), 10.0) + 10.0, 10.0))
    busiest = int(hist.argmax())
    pct = np.percentile(d, [5, 25, 50, 75, 95])
    return {"places": len(points), "nn_p5_p25_p50_p75_p95_km": [round(float(x), 1) for x in pct],
            "nn_cv": round(float(d.std() / d.mean()), 3),
            "busiest_band_km": [float(edges[busiest]), float(edges[busiest + 1])],
            "busiest_band_share": round(float(hist[busiest] / len(d)), 3),
            "under_20_km_share": round(float((d < 20.0).mean()), 3), "over_80_km_share": round(float((d > 80.0).mean()), 3),
            "psi6": round(psi6(points, index), 3)}


def summarise(path):
    world = json.load(open(path, encoding="utf-8"))
    sites = world["sites"]
    radius = world["radius_km"]
    out = {"world": path, "seed": world["seed"], "year": round(world["year"]), "people": sum(s["pop"] for s in sites)}
    out["sites"] = spread(np.array([s["dir"] for s in sites]), radius)
    out["cells"] = spread(np.array([s["cell_dir"] for s in sites]), radius)
    if world.get("outlying"):
        every = [s["dir"] for s in sites] + [o["dir"] for o in world["outlying"]]
        out["sites_with_outlying"] = spread(np.array(every), radius)
    river = np.array([s["river_km"] for s in sites if s["river_km"] >= 0.0])
    out["river"] = {"within_0.5_km": round(float((river < 0.5).mean()), 3), "within_2_km": round(float((river < 2.0).mean()), 3),
                    "median_km": round(float(np.median(np.minimum(river, 99.0))), 2)} if len(river) else {}
    out["coastal_share"] = round(sum(bool(s["coast"]) for s in sites) / len(sites), 3)
    levels = {}
    for s in sites:
        levels[int(s["level"])] = levels.get(int(s["level"]), 0) + 1
    out["levels"] = {k: levels[k] for k in sorted(levels)}
    lands = {}
    for s in sites:
        kind = BIOMES.get(int(s["biome"]), str(s["biome"]))
        entry = lands.setdefault(kind, [0, 0])
        entry[0] += 1
        entry[1] += s["pop"]
    out["by_biome"] = {k: {"places": v[0], "people": v[1]} for k, v in sorted(lands.items(), key=lambda kv: -kv[1][0])}
    pops = np.sort(np.array([s["pop"] for s in sites]))[::-1]
    out["largest"] = [int(p) for p in pops[:5]]
    out["median_people"] = int(np.median(pops))
    return out


def main():
    args = sys.argv[1:]
    target = None
    if "--json" in args:
        at = args.index("--json")
        target = args[at + 1]
        del args[at:at + 2]
    results = [summarise(p) for p in args]
    for r in results:
        print(json.dumps(r, indent=1))
    if target:
        with open(target, "w", encoding="utf-8", newline="\n") as f:
            json.dump(results, f, indent=1)


if __name__ == "__main__":
    main()

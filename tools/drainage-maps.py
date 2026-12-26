"""Draws and measures the drainage dumps of `write drainage maps` (sim/tests/hydrology/drainage_maps_test.cpp).

    py -3.12 tools/drainage-maps.py build/drainage/seed1.bin [more.bin] --out build/drainage

For each dump: <name>-world.png (the whole planet), <name>-region<i>.png (six places, the same ones in every
dump of the same planet when --places is given) and a line of measurements.
"""

import argparse
import json
import math
import os
import struct

import numpy as np
from PIL import Image, ImageDraw

RIVER_KM3 = 1.5


class Planet:
    def __init__(self, path):
        with open(path, "rb") as f:
            raw = f.read()
        n, sea, radius = struct.unpack_from("<idd", raw, 0)
        at = 20

        def take(dtype, count):
            nonlocal at
            a = np.frombuffer(raw, dtype, count, at)
            at += a.nbytes
            return a

        self.n, self.sea, self.radius = n, sea, radius
        self.lat = take(np.float32, n)
        self.lon = take(np.float32, n)
        self.area = take(np.float32, n).astype(np.float64)
        self.nbr = take(np.int32, n * 6).reshape(n, 6)
        self.elev = take(np.float32, n)
        self.filled = take(np.float32, n)
        self.receiver = take(np.int32, n)
        self.flow = take(np.float32, n)
        self.lake = take(np.uint8, n)
        self.land = take(np.uint8, n)
        self.xyz = np.stack(
            [np.cos(self.lat) * np.cos(self.lon), np.cos(self.lat) * np.sin(self.lon), np.sin(self.lat)], axis=1
        ).astype(np.float64)
        self.cell_km = math.sqrt(4 * math.pi / n) * radius

    def river(self):
        return (self.land == 1) & (self.flow >= RIVER_KM3) & (self.lake == 0) & (self.receiver >= 0)


def lake_shape(p):
    """How many lakes, and how many of them are strung out: longer than three cells and thin."""
    seen = np.zeros(p.n, bool)
    count = strings = 0
    for c in np.nonzero(p.lake == 1)[0]:
        if seen[c]:
            continue
        pool, seen[c] = [c], True
        for x in pool:
            for k in p.nbr[x]:
                if k >= 0 and p.lake[k] and not seen[k]:
                    seen[k] = True
                    pool.append(k)
        count += 1
        inside = sum(1 for x in pool for k in p.nbr[x] if k >= 0 and p.lake[k])
        if len(pool) >= 4 and inside / len(pool) <= 2.4:
            strings += 1
    return {"lakes": count, "string_lakes": strings}


def measure(p):
    river = p.river()
    idx = np.nonzero(river)[0]
    to = p.receiver[idx]
    land_km2 = p.area[p.land == 1].sum()
    a, b = p.xyz[idx], p.xyz[to]
    length = np.arccos(np.clip((a * b).sum(1), -1, 1)) * p.radius
    donors = np.zeros(p.n, np.int32)
    np.add.at(donors, to, 1)
    joins = int(((donors >= 2) & river).sum())

    # Strahler order, in an order with every cell before the one it drains to (by filled height).
    order_cells = idx[np.argsort(-p.filled[idx], kind="stable")]
    best = np.zeros(p.n, np.int32)
    twice = np.zeros(p.n, bool)
    strahler = np.zeros(p.n, np.int32)
    for c in order_cells:
        s = best[c] + 1 if twice[c] else max(best[c], 1)
        strahler[c] = s
        r = p.receiver[c]
        if s > best[r]:
            best[r], twice[r] = s, False
        elif s == best[r]:
            twice[r] = True
    streams = {}
    for c in idx:
        r = p.receiver[c]
        if not river[r] or strahler[r] != strahler[c]:
            streams[int(strahler[c])] = streams.get(int(strahler[c]), 0) + 1

    # Which way each river cell flows, in its own east/north frame.
    lat, lon = p.lat[idx], p.lon[idx]
    east = np.stack([-np.sin(lon), np.cos(lon), np.zeros_like(lon)], axis=1)
    north = np.stack([-np.sin(lat) * np.cos(lon), -np.sin(lat) * np.sin(lon), np.cos(lat)], axis=1)
    heading = np.full(p.n, np.nan)
    d = b - a
    heading[idx] = np.arctan2((d * north).sum(1), (d * east).sum(1))

    def turn(x, y):
        return abs((heading[x] - heading[y] + math.pi) % (2 * math.pi) - math.pi)

    # Persistent parallel channels: a second river one or two cells off, not joined to this one within six
    # cells downstream, flowing the same way, and the same again two cells further down both.
    def downstream(c, steps):
        out = [c]
        for _ in range(steps):
            r = p.receiver[c]
            if r < 0 or not river[r]:
                break
            c = r
            out.append(c)
        return out

    rng = np.random.default_rng(1)
    sample = idx if len(idx) <= 6000 else rng.choice(idx, 6000, replace=False)
    parallel = counted = 0
    for c in sample:
        mine = downstream(int(c), 6)
        if len(mine) < 3:
            continue
        counted += 1
        ring = {int(k) for k in p.nbr[c] if k >= 0}
        ring |= {int(k) for r in list(ring) for k in p.nbr[r] if k >= 0}
        for k in ring:
            if not river[k] or k in mine:
                continue
            other = downstream(k, 6)
            if len(other) < 3 or set(other) & set(mine) or int(c) in other:
                continue
            if turn(c, k) < math.radians(25) and turn(mine[2], other[2]) < math.radians(25):
                parallel += 1
                break

    # Straight runs: how often a reach goes on in the direction of the one before it (the grid's own lines).
    follows = [(c, p.receiver[c]) for c in idx if river[p.receiver[c]]]
    straight = sum(1 for x, y in follows if turn(x, y) < math.radians(12)) / max(1, len(follows))

    # Sinuosity over windows of eight reaches.
    sins = []
    for c in sample:
        path = downstream(int(c), 8)
        if len(path) < 9:
            continue
        pts = p.xyz[path]
        steps = np.arccos(np.clip((pts[1:] * pts[:-1]).sum(1), -1, 1)).sum()
        chord = math.acos(float(np.clip(pts[0] @ pts[-1], -1, 1)))
        sins.append(steps / max(chord, 1e-9))

    top = sorted(streams)
    ratios = [streams[k] / streams[k + 1] for k in top[:-1] if k + 1 in streams and streams[k + 1] >= 5]
    return {
        "land_km2": round(float(land_km2)),
        "river_cells": int(river.sum()),
        "river_share_of_land_cells": round(float(river.sum() / max(1, p.land.sum())), 4),
        "drainage_density_km_per_1000km2": round(float(length.sum() / land_km2 * 1000), 3),
        "joins_per_100_river_cells": round(100.0 * joins / max(1, int(river.sum())), 2),
        "max_strahler": max(top) if top else 0,
        "bifurcation_ratio": round(float(np.exp(np.mean(np.log(ratios)))), 2) if ratios else 0.0,
        "parallel_share": round(parallel / max(1, counted), 3),
        "straight_share": round(float(straight), 3),
        "sinuosity_8": round(float(np.median(sins)), 3) if sins else 0.0,
        "lake_cells": int(p.lake.sum()),
        **lake_shape(p),
        "largest_flow_km3": round(float(p.flow.max()), 1),
    }


def hillshade_colour(p, exaggerate):
    """A colour a cell: height tints, lit from the north-west."""
    h = np.where(p.land == 1, p.elev - p.sea, 0.0).astype(np.float64)
    nb = np.where(p.nbr >= 0, p.nbr, np.arange(p.n)[:, None])
    lat, lon = p.lat.astype(np.float64), p.lon.astype(np.float64)
    east = np.stack([-np.sin(lon), np.cos(lon), np.zeros_like(lon)], axis=1)
    north = np.stack([-np.sin(lat) * np.cos(lon), -np.sin(lat) * np.sin(lon), np.cos(lat)], axis=1)
    gx = np.zeros(p.n)
    gy = np.zeros(p.n)
    for k in range(6):
        d = p.xyz[nb[:, k]] - p.xyz
        dist = np.linalg.norm(d, axis=1) * p.radius * 1000.0
        dist = np.where(dist < 1, 1, dist)
        dh = h[nb[:, k]] - h
        gx += dh * (d * east).sum(1) * p.radius * 1000.0 / dist**2
        gy += dh * (d * north).sum(1) * p.radius * 1000.0 / dist**2
    gx *= exaggerate / 3.0
    gy *= exaggerate / 3.0
    normal = np.stack([-gx, -gy, np.ones(p.n)], axis=1)
    normal /= np.linalg.norm(normal, axis=1)[:, None]
    sun = np.array([-0.6, 0.6, 0.53])
    light = np.clip(normal @ sun, 0.0, 1.0)
    stops = np.array([0, 200, 500, 1000, 2000, 3500, 6000], dtype=float)
    cols = np.array(
        [[92, 128, 84], [118, 145, 88], [160, 160, 100], [168, 140, 98], [150, 122, 102], [176, 168, 160], [245, 245, 245]],
        dtype=float,
    )
    rgb = np.stack([np.interp(h, stops, cols[:, i]) for i in range(3)], axis=1)
    rgb *= (0.45 + 0.85 * light)[:, None]
    depth = np.clip((p.sea - p.elev) / 5000.0, 0, 1)
    sea = np.stack([46 - 26 * depth, 74 - 36 * depth, 112 - 40 * depth], axis=1)
    rgb = np.where((p.land == 1)[:, None], rgb, sea)
    rgb = np.where((p.lake == 1)[:, None], np.array([70, 120, 190.0]), rgb)
    return np.clip(rgb, 0, 255).astype(np.uint8)


class Lookup:
    """The cell under a direction, by buckets of latitude and longitude."""

    def __init__(self, p):
        self.p = p
        self.rows = int(math.pi / (1.2 * p.cell_km / p.radius))
        self.cols = 2 * self.rows

    def image(self, dirs, colour):
        # A walk from a coarse start to the nearest centre, all pixels at once.
        p = self.p
        flat = dirs.reshape(-1, 3)
        if not hasattr(self, "seed_grid"):
            lat = np.arcsin(np.clip(p.xyz[:, 2], -1, 1))
            lon = np.arctan2(p.xyz[:, 1], p.xyz[:, 0])
            r = np.clip(((lat / math.pi + 0.5) * self.rows).astype(int), 0, self.rows - 1)
            c = np.clip(((lon / (2 * math.pi) + 0.5) * self.cols).astype(int), 0, self.cols - 1)
            grid = np.full((self.rows, self.cols), -1, np.int64)
            grid[r, c] = np.arange(p.n)
            for _ in range(self.cols):
                empty = grid < 0
                if not empty.any():
                    break
                grid = np.where(empty, np.roll(grid, 1, axis=1), grid)
                empty = grid < 0
                grid = np.where(empty, np.roll(grid, 1, axis=0), grid)
            self.seed_grid = grid
        lat = np.arcsin(np.clip(flat[:, 2], -1, 1))
        lon = np.arctan2(flat[:, 1], flat[:, 0])
        r = np.clip(((lat / math.pi + 0.5) * self.rows).astype(int), 0, self.rows - 1)
        c = np.clip(((lon / (2 * math.pi) + 0.5) * self.cols).astype(int), 0, self.cols - 1)
        at = self.seed_grid[r, c]
        live = np.arange(len(at))
        nb = np.where(p.nbr >= 0, p.nbr, np.arange(p.n)[:, None])
        for _ in range(4000):
            if not len(live):
                break
            cand = nb[at[live]]
            dots = np.einsum("ijk,ik->ij", p.xyz[cand], flat[live])
            best = dots.argmax(1)
            better = dots[np.arange(len(live)), best] > np.einsum("ik,ik->i", p.xyz[at[live]], flat[live]) + 1e-12
            at[live[better]] = cand[np.arange(len(live)), best][better]
            live = live[better]
        return colour[at].reshape(dirs.shape[0], dirs.shape[1], 3)


def draw_rivers(img, p, project, least, scale):
    """Rivers as lines over the picture, wider with more water. `project` gives pixels (or nan)."""
    idx = np.nonzero((p.land == 1) & (p.flow >= least) & (p.receiver >= 0))[0]
    a = project(p.xyz[idx])
    b = project(p.xyz[p.receiver[idx]])
    draw = ImageDraw.Draw(img)
    for i, c in enumerate(idx):
        if not (np.isfinite(a[i]).all() and np.isfinite(b[i]).all()):
            continue
        if np.linalg.norm(a[i] - b[i]) > img.width / 4:
            continue
        w = max(1, int(round(scale * (0.55 + 0.55 * math.log(max(p.flow[c], RIVER_KM3) / RIVER_KM3, 4)))))
        draw.line([tuple(a[i]), tuple(b[i])], fill=(40, 110, 235), width=w)


def world(p, look, colour, path, width=3600):
    height = width // 2
    lon = (np.arange(width) + 0.5) / width * 2 * math.pi - math.pi
    lat = math.pi / 2 - (np.arange(height) + 0.5) / height * math.pi
    lo, la = np.meshgrid(lon, lat)
    dirs = np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)], axis=2)
    img = Image.fromarray(look.image(dirs, colour))

    def project(v):
        x = (np.arctan2(v[:, 1], v[:, 0]) + math.pi) / (2 * math.pi) * width
        y = (math.pi / 2 - np.arcsin(np.clip(v[:, 2], -1, 1))) / math.pi * height
        return np.stack([x, y], axis=1)

    draw_rivers(img, p, project, 4.0, 1.0)
    img.save(path)


def region(p, look, colour, centre, span_km, path, size=1600):
    lat, lon = centre
    up = np.array([math.cos(lat) * math.cos(lon), math.cos(lat) * math.sin(lon), math.sin(lat)])
    east = np.array([-math.sin(lon), math.cos(lon), 0.0])
    north = np.cross(up, east)
    half = span_km / 2 / p.radius
    u = ((np.arange(size) + 0.5) / size * 2 - 1) * half
    uu, vv = np.meshgrid(u, -u)
    dirs = up[None, None, :] + uu[:, :, None] * east + vv[:, :, None] * north
    dirs /= np.linalg.norm(dirs, axis=2)[:, :, None]
    img = Image.fromarray(look.image(dirs, colour))

    def project(v):
        z = v @ up
        keep = z > 0.5
        x = (v @ east) / np.where(keep, z, 1)
        y = (v @ north) / np.where(keep, z, 1)
        out = np.stack([(x / half + 1) / 2 * size, (1 - y / half) / 2 * size], axis=1)
        out[~keep] = np.nan
        return out

    draw_rivers(img, p, project, RIVER_KM3, 2.0 * 1200.0 / span_km)
    img.save(path)


def choose_places(p, count, span_km):
    """Places worth looking at: the mouths of the greatest rivers, far enough apart."""
    mouths = np.nonzero((p.land == 1) & (p.receiver >= 0))[0]
    mouths = mouths[p.land[p.receiver[mouths]] == 0]
    mouths = mouths[np.argsort(-p.flow[mouths])]
    chosen = []
    for c in mouths:
        if all(math.acos(float(np.clip(p.xyz[c] @ p.xyz[o], -1, 1))) * p.radius > span_km for o in chosen):
            chosen.append(c)
        if len(chosen) == count:
            break
    out = []
    for c in chosen:
        # A little inland: the middle of the biggest stem a third of the span up.
        at = int(c)
        travelled = 0.0
        while travelled < span_km * 0.3:
            up = [k for k in p.nbr[at] if k >= 0 and p.receiver[k] == at and p.land[k]]
            if not up:
                break
            at = int(max(up, key=lambda k: p.flow[k]))
            travelled += p.cell_km
        out.append([float(p.lat[at]), float(p.lon[at])])
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dumps", nargs="+")
    ap.add_argument("--out", default="build/drainage")
    ap.add_argument("--places", help="a places file to read, or to write when it does not exist")
    ap.add_argument("--span", type=float, default=1800.0)
    ap.add_argument("--regions", type=int, default=4)
    ap.add_argument("--no-world", action="store_true")
    ap.add_argument("--suffix", default="")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    places = {}
    if args.places and os.path.exists(args.places):
        with open(args.places) as f:
            places = json.load(f)
    for path in args.dumps:
        name = os.path.splitext(os.path.basename(path))[0]
        p = Planet(path)
        print(name, json.dumps(measure(p)))
        colour = hillshade_colour(p, 40.0)
        look = Lookup(p)
        if not args.no_world:
            world(p, look, colour, os.path.join(args.out, f"{name}{args.suffix}-world.png"))
        if name not in places:
            places[name] = choose_places(p, args.regions, args.span)
        for i, centre in enumerate(places[name][: args.regions]):
            region(p, look, colour, centre, args.span, os.path.join(args.out, f"{name}{args.suffix}-region{i}.png"))
    if args.places:
        with open(args.places, "w") as f:
            json.dump(places, f)


if __name__ == "__main__":
    main()

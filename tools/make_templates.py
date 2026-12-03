#!/usr/bin/env python3
"""Generates the hand-authored planet templates (technical design 2.6).

Each template is an equirectangular 16-bit grayscale PNG heightmap: row 0 is
latitude +90, column 0 is longitude -180, and sample value 0..65535 maps
linearly to -11000..+9000 m (the core's kTemplateMinM and kTemplateMaxM).
Shapes come from fixed seeds and parameters, so running the script again
reproduces the committed files byte for byte.

    py -3.12 -m pip install -r tools/requirements.txt
    py -3.12 tools/make_templates.py           # writes game/assets/templates/
    py -3.12 tools/make_templates.py --preview # also writes colour previews to build/
"""
import argparse
import json
import os
import struct
import zlib

import numpy as np

WIDTH, HEIGHT = 1024, 512
MIN_M, MAX_M = -11000.0, 9000.0
OUT_DIR = os.path.join(os.path.dirname(__file__), "..", "game", "assets", "templates")


# --- Noise -------------------------------------------------------------------

class Noise3:
    """Seeded 3D gradient noise, vectorized over arrays of points."""

    def __init__(self, seed):
        rng = np.random.default_rng(seed)
        perm = rng.permutation(256)
        self.perm = np.concatenate([perm, perm]).astype(np.int64)
        angles = rng.uniform(0, 2 * np.pi, 256)
        zs = rng.uniform(-1, 1, 256)
        r = np.sqrt(1 - zs * zs)
        self.grads = np.stack([r * np.cos(angles), r * np.sin(angles), zs], axis=1)

    def __call__(self, x, y, z):
        xi, yi, zi = np.floor(x).astype(np.int64), np.floor(y).astype(np.int64), np.floor(z).astype(np.int64)
        xf, yf, zf = x - xi, y - yi, z - zi
        xi, yi, zi = xi & 255, yi & 255, zi & 255

        def fade(t):
            return t * t * t * (t * (t * 6 - 15) + 10)

        u, v, w = fade(xf), fade(yf), fade(zf)
        p = self.perm
        total = 0.0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    h = p[p[p[xi + dx] + yi + dy] + zi + dz]
                    g = self.grads[h]
                    dot = g[..., 0] * (xf - dx) + g[..., 1] * (yf - dy) + g[..., 2] * (zf - dz)
                    wx = u if dx else 1 - u
                    wy = v if dy else 1 - v
                    wz = w if dz else 1 - w
                    total = total + wx * wy * wz * dot
        return total * 1.6

    def fbm(self, pts, octaves, freq=1.0, gain=0.5):
        total, amp, norm = 0.0, 1.0, 0.0
        for o in range(octaves):
            off = np.array([17.3 * o, -9.1 * o, 5.7 * o])
            q = pts * freq + off
            total = total + amp * self(q[..., 0], q[..., 1], q[..., 2])
            norm += amp
            amp *= gain
            freq *= 2.0
        return total / norm

    def ridged(self, pts, octaves, freq=1.0):
        total, amp, norm, weight = 0.0, 1.0, 0.0, 1.0
        for o in range(octaves):
            off = np.array([-3.7 * o, 11.1 * o, 7.7 * o])
            q = pts * freq + off
            r = 1.0 - np.abs(self(q[..., 0], q[..., 1], q[..., 2]))
            r = r * r * weight
            weight = np.clip(r * 2, 0, 1)
            total = total + amp * r
            norm += amp
            amp *= 0.5
            freq *= 2.0
        return total / norm


# --- Sphere helpers ------------------------------------------------------------

def sphere_points():
    lat = (0.5 - (np.arange(HEIGHT) + 0.5) / HEIGHT) * np.pi
    lon = (np.arange(WIDTH) + 0.5) / WIDTH * 2 * np.pi - np.pi
    lon_g, lat_g = np.meshgrid(lon, lat)
    pts = np.stack([np.cos(lat_g) * np.cos(lon_g), np.cos(lat_g) * np.sin(lon_g), np.sin(lat_g)], axis=-1)
    return pts, lat_g, lon_g


def direction(lat_deg, lon_deg):
    la, lo = np.radians(lat_deg), np.radians(lon_deg)
    return np.array([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)])


def cap(pts, lat_deg, lon_deg, radius_deg, stretch=(1.0, 1.0)):
    """Smooth blob around a point: 1 at the center, 0 beyond radius. stretch
    scales the north-south and east-west extent (for elongated continents)."""
    c = direction(lat_deg, lon_deg)
    north = direction(lat_deg + 90, lon_deg) if lat_deg <= 0 else -direction(lat_deg - 90, lon_deg + 180)
    north = north - c * np.dot(north, c)
    north /= np.linalg.norm(north)
    east = np.cross(north, c)
    dn = pts @ north / stretch[0]
    de = pts @ east / stretch[1]
    dc = np.clip(pts @ c, -1, 1)
    ang = np.degrees(np.arctan2(np.sqrt(dn * dn + de * de), dc))
    t = np.clip(1 - ang / radius_deg, 0, 1)
    return t * t * (3 - 2 * t)


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def warp(pts, seed, strength=0.22, freq=1.6):
    """Domain warp: displaces sample points by smooth noise for ragged shapes."""
    n = Noise3(seed + 7)
    d = np.stack([n.fbm(pts + o, 4, freq=freq) for o in (0.0, 3.3, 7.1)], axis=-1)
    q = pts + strength * d
    return q / np.linalg.norm(q, axis=-1, keepdims=True)


def normalize_land(signal, area, land_share):
    """Shifts the signal so land (> 0) covers land_share of the surface, then
    scales it so the land part has unit spread."""
    flat, w = signal.ravel(), area.ravel()
    order = np.argsort(flat)
    cum = np.cumsum(w[order]) / w.sum()
    threshold = flat[order][np.searchsorted(cum, 1.0 - land_share)]
    z = signal - threshold
    spread = np.sqrt(np.average(z[z > 0] ** 2, weights=area[z > 0]))
    return z / spread


def to_elevation(z, pts, seed, mountain_bias=None, interior_basin=0.0):
    """Turns a land signal (> 0 land, unit spread) into metres with shelves,
    lowlands and mountain ranges."""
    n = Noise3(seed + 100)
    ridges = n.ridged(warp(pts, seed + 5, 0.15, 2.0), 6, freq=2.4)
    detail = n.fbm(pts, 4, freq=14.0)
    land = z > 0
    lowland = 80 + 650 * np.power(np.clip(z, 0, 3.0), 1.15)
    # Ranges are strongest a little inland of the coast; the bias can pin them to one side.
    coast_band = smoothstep(0.05, 0.35, z) * (1 - smoothstep(0.9, 1.8, z))
    range_mask = smoothstep(0.38, 0.72, ridges) * (0.45 + 0.55 * coast_band)
    if mountain_bias is not None:
        range_mask = range_mask * mountain_bias
    elev_land = lowland + 4600 * range_mask * ridges + 140 * detail
    if interior_basin:
        elev_land -= interior_basin * smoothstep(0.8, 2.0, z) * 900
        elev_land = np.maximum(elev_land, 40 + 80 * np.abs(detail))
    depth = -z
    elev_sea = -50 - 150 * smoothstep(0, 0.12, depth) - 4100 * smoothstep(0.1, 0.8, depth)
    elev_sea += 1100 * smoothstep(0.55, 0.9, n.ridged(pts + 4.0, 4, freq=1.9)) * smoothstep(0.6, 1.4, depth)
    elev_sea += 220 * detail
    return np.where(land, elev_land, elev_sea)


# --- Archetypes ------------------------------------------------------------------

def supercontinent(pts, lat, lon, area):
    n = Noise3(1101)
    q = warp(pts, 1101, 0.3, 1.4)
    blob = cap(q, 10, 15, 78, stretch=(1.2, 1.0))
    signal = blob * 2.2 + n.fbm(q, 6, freq=1.8) * 1.0
    z = normalize_land(signal, area, 0.33)
    # A wall of mountains along the western margin catches the westerly rain.
    lon_d = np.degrees(lon)
    west = smoothstep(-70, -45, lon_d) * (1 - smoothstep(-25, 0, lon_d))
    bias = 0.35 + 1.3 * west
    return to_elevation(z, pts, 1101, mountain_bias=bias, interior_basin=1.0)


def archipelago(pts, lat, lon, area):
    n = Noise3(2202)
    q = warp(pts, 2202, 0.18, 2.5)
    islands = n.fbm(q, 6, freq=4.2)
    swells = n.fbm(pts + 9.0, 3, freq=1.3)
    z = normalize_land(islands + 0.5 * swells, area, 0.15)
    return to_elevation(z, pts, 2202, mountain_bias=np.full(lat.shape, 0.75))


def twin_continents(pts, lat, lon, area):
    n = Noise3(3303)
    q = warp(pts, 3303, 0.25, 1.5)
    west = cap(q, 5, -100, 46, stretch=(2.3, 0.62))   # runs north to south
    east = cap(q, 32, 70, 46, stretch=(0.78, 2.1))    # spreads east to west
    signal = np.maximum(west, east) * 2.3 + n.fbm(q, 6, freq=1.9) * 0.9
    z = normalize_land(signal, area, 0.30)
    return to_elevation(z, pts, 3303)


TEMPLATES = [
    {
        "id": "supercontinent",
        "name": "Supercontinent",
        "lesson": "One vast landmass: its heart lies thousands of kilometres from the sea, and a western mountain wall steals the rain, so the interior turns to desert.",
        "make": supercontinent,
    },
    {
        "id": "archipelago",
        "name": "Archipelago",
        "lesson": "Islands scattered across a world ocean: no place is far from water, so climates stay mild and wet, but the land is broken into many small pieces.",
        "make": archipelago,
    },
    {
        "id": "twin_continents",
        "name": "Twin continents",
        "lesson": "Two continents across a wide ocean: one runs north to south through every climate band, the other spreads east to west along one band, and the ocean keeps them apart.",
        "make": twin_continents,
    },
]


# --- Output ------------------------------------------------------------------------

def write_png16(path, samples):
    h, w = samples.shape
    raw = b"".join(b"\x00" + samples[r].astype(">u2").tobytes() for r in range(h))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 16, 0, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def write_preview(path, elev):
    """8-bit RGB preview: blue ocean by depth, green-to-brown land by height."""
    h, w = elev.shape
    rgb = np.zeros((h, w, 3))
    sea = elev <= 0
    d = np.clip(-elev / 6000, 0, 1)[..., None]
    rgb[sea] = (np.array([70, 130, 200]) * (1 - d) + np.array([15, 35, 90]) * d)[sea]
    t = np.clip(elev / 4500, 0, 1)[..., None]
    rgb[~sea] = (np.array([90, 150, 80]) * (1 - t) + np.array([170, 140, 110]) * t)[~sea]
    rgb = rgb.astype(np.uint8)
    raw = b"".join(b"\x00" + rgb[r].tobytes() for r in range(h))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--preview", action="store_true", help="also write colour previews to build/templates/")
    args = parser.parse_args()

    os.makedirs(OUT_DIR, exist_ok=True)
    pts, lat, lon = sphere_points()
    area = np.cos(lat)
    index = []
    for t in TEMPLATES:
        elev = t["make"](pts, lat, lon, area)
        elev = np.clip(elev, MIN_M, MAX_M)
        samples = np.round((elev - MIN_M) / (MAX_M - MIN_M) * 65535).astype(np.uint16)
        write_png16(os.path.join(OUT_DIR, t["id"] + ".png"), samples)
        land = float((area * (elev > 0)).sum() / area.sum())
        print(f"{t['id']}: land {land:.0%}, elevation {elev.min():.0f} to {elev.max():.0f} m")
        if args.preview:
            prev_dir = os.path.join(os.path.dirname(__file__), "..", "build", "templates")
            os.makedirs(prev_dir, exist_ok=True)
            write_preview(os.path.join(prev_dir, t["id"] + "_preview.png"), elev)
        index.append({"id": t["id"], "name": t["name"], "file": t["id"] + ".png", "lesson": t["lesson"]})
    with open(os.path.join(OUT_DIR, "templates.json"), "w", newline="\n") as f:
        json.dump({"elevation_range_m": [MIN_M, MAX_M], "templates": index}, f, indent=2)
        f.write("\n")


if __name__ == "__main__":
    main()

"""Draws the storm model's tracks and maps as PNGs.

    $env:STORM_MAPS = "build/storm-maps"
    build/sim_tests.exe "-tc=storms: write maps*" --no-skip
    py -3.12 tools/storm-maps.py build/storm-maps

One picture a planet: the year's great storms, the yearly chance of a cyclone's gales, the days under fronts and
thunderstorms, and every system alive at one moment.
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

SCALE = 5  # pixels a cell
KINDS = ["cyclone", "front", "thunder", "monsoon", "dust"]
COLOURS = [(255, 80, 70), (90, 190, 255), (255, 225, 60), (90, 235, 140), (225, 160, 90)]


def read(path):
    fields, tracks, now, size = {}, [], [], (180, 90)
    for line in path.read_text().splitlines():
        part = line.split()
        if part[0] == "grid":
            size = (int(part[1]), int(part[2]))
        elif part[0] == "field":
            fields[part[1]] = [float(v) for v in part[2:]]
        elif part[0] == "track":
            v = [float(x) for x in part[4:]]
            tracks.append((int(part[2]), float(part[3]), [v[i:i + 3] for i in range(0, len(v), 3)]))
        elif part[0] == "now":
            now.append((int(part[1]), *map(float, part[2:6]), int(part[6])))
    return size, fields, tracks, now


def base_map(size, land, value=None, top=1.0, hot=(255, 60, 40)):
    """The land in grey, row 0 at the south; a field laid over it up to `top`."""
    w, h = size
    img = Image.new("RGB", (w, h))
    for y in range(h):
        for x in range(w):
            c = y * w + x
            sea, soil = (14, 24, 44), (78, 78, 66)
            col = [sea[i] + (soil[i] - sea[i]) * land[c] for i in range(3)]
            if value is not None:
                a = max(0.0, min(1.0, value[c] / top)) ** 0.8
                col = [col[i] + (hot[i] - col[i]) * a for i in range(3)]
            img.putpixel((x, h - 1 - y), tuple(int(v) for v in col))
    return img.resize((w * SCALE, h * SCALE), Image.NEAREST)


def point(size, lat, lon):
    return ((lon + 180.0) / 360.0 * size[0] * SCALE, (90.0 - lat) / 180.0 * size[1] * SCALE)


def draw_tracks(img, size, tracks, kind):
    d = ImageDraw.Draw(img)
    for k, peak, nodes in tracks:
        if k != kind:
            continue
        for a, b in zip(nodes, nodes[1:]):
            if abs(a[1] - b[1]) > 180:
                continue
            wind = b[2]
            colour = (255, 255, 255) if wind >= 50 else (255, 90, 60) if wind >= 33 else (255, 190, 60) if wind >= 17 else (150, 150, 150)
            d.line([point(size, a[0], a[1]), point(size, b[0], b[1])], fill=colour, width=2 if wind >= 33 else 1)
        x, y = point(size, nodes[0][0], nodes[0][1])
        d.ellipse([x - 2, y - 2, x + 2, y + 2], fill=(80, 255, 120))


def draw_now(img, size, now):
    d = ImageDraw.Draw(img, "RGBA")
    for kind, lat, lon, radius, strength, spin in now:
        x, y = point(size, lat, lon)
        ry = radius / 111.2 / 180.0 * size[1] * SCALE
        rx = ry / max(0.25, __import__("math").cos(lat * 3.14159 / 180.0))
        r, g, b = COLOURS[kind]
        d.ellipse([x - rx, y - ry, x + rx, y + ry], fill=(r, g, b, int(40 + 150 * strength)), outline=(r, g, b, 255))


def labelled(img, text):
    out = Image.new("RGB", (img.width, img.height + 18), (0, 0, 0))
    out.paste(img, (0, 18))
    d = ImageDraw.Draw(out)
    d.text((6, 3), text, fill=(235, 235, 235))
    # the equator and the thirtieth parallels
    for lat in (-60, -30, 0, 30, 60):
        y = 18 + (90 - lat) / 180.0 * img.height
        for x in range(0, img.width, 12):
            d.line([(x, y), (x + 3, y)], fill=(110, 110, 110))
    return out


def main(folder):
    for path in sorted(Path(folder).glob("*.txt")):
        size, f, tracks, now = read(path)
        name, land = path.stem, f["land"]
        total = lambda key: [sum(f[f"{key}{s}"][c] for s in range(4)) for c in range(len(land))]
        panels = []
        img = base_map(size, land)
        draw_tracks(img, size, tracks, 0)
        panels.append(labelled(img, f"{name}: one year of cyclones (green: birth; yellow gale, red severe, white 50+ m/s)"))
        passes = total("passes")
        panels.append(labelled(base_map(size, land, passes, max(0.05, max(passes))),
                               f"{name}: cyclone gales, chance in each season summed over the year (full red = {max(passes):.2f})"))
        fronts = total("fronts")
        img = base_map(size, land, fronts, max(1.0, max(fronts)), (90, 190, 255))
        panels.append(labelled(img, f"{name}: days a year under fronts (full = {max(fronts):.0f})"))
        img = base_map(size, land)
        draw_tracks(img, size, tracks, 1)
        panels.append(labelled(img, f"{name}: one year of great fronts"))
        thunder = total("thunder")
        panels.append(labelled(base_map(size, land, thunder, max(1.0, max(thunder)), (255, 225, 60)),
                               f"{name}: days a year with thunderstorms (full = {max(thunder):.0f})"))
        img = base_map(size, land)
        draw_now(img, size, now)
        panels.append(labelled(img, f"{name}: alive at one moment: cyclone red, front blue, thunder yellow, monsoon green, dust brown"))
        w, h = panels[0].size
        sheet = Image.new("RGB", (w * 2 + 8, h * 3 + 16), (40, 40, 40))
        for i, p in enumerate(panels):
            sheet.paste(p, ((i % 2) * (w + 8), (i // 2) * (h + 8)))
        out = path.with_suffix(".png")
        sheet.save(out)
        print(out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "build/storm-maps")

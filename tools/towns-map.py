"""Draws where the towns and cities of a history stand (Towns and Cities sprint).

Reads the CSV the native diagnostic writes
(SOCIETAS_MAP=<csv> build/sim_tests -tc="towns timeline (diagnostic)" --no-skip)
and writes a PNG: the land people live near, its rivers (great rivers darker)
and coasts, every village as a small dot, each town, city and great city in
its own colour and size, the cells their footprints cover, and the quarters
left as ruins when towns shrank.

    py -3.12 tools/towns-map.py <map.csv> <out.png> [title]
"""
import csv
import math
import sys

from PIL import Image, ImageDraw

LAND = (214, 210, 186)
COAST = (236, 222, 170)
RIVER = (120, 170, 215)
GREAT_RIVER = (40, 100, 180)
QUARTER = (240, 170, 90)
VILLAGE = (90, 90, 80)
RANKS = {3: ("towns", (230, 120, 20), 4), 4: ("cities", (200, 30, 30), 7), 5: ("great cities", (140, 0, 140), 10)}
RUIN = (60, 60, 60)


def main():
    src, out = sys.argv[1], sys.argv[2]
    title = sys.argv[3] if len(sys.argv) > 3 else ""
    rows = list(csv.DictReader(open(src, newline="")))
    cells = [r for r in rows if r["kind"] == "cell"]
    lat0 = sum(float(r["lat"]) for r in cells) / len(cells)
    k = math.cos(math.radians(lat0))
    lon0 = sum(float(r["lon"]) for r in cells) / len(cells)

    def xy(r):
        lon = (float(r["lon"]) - lon0 + 540.0) % 360.0 - 180.0  # around the middle, across the date line
        return lon * k, float(r["lat"])

    pts = [xy(r) for r in cells]
    x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
    y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
    width = 1800
    scale = (width - 40) / max(x1 - x0, 1e-6)
    height = int((y1 - y0) * scale) + 120
    img = Image.new("RGB", (width, height), (40, 60, 80))
    d = ImageDraw.Draw(img)

    def px(r):
        x, y = xy(r)
        return 20 + (x - x0) * scale, 100 + (y1 - y) * scale

    cell = max(2.0, 0.25 * scale)  # a level-8 cell is about a quarter of a degree
    for r in cells:
        x, y = px(r)
        river, coast = int(r["a"]), int(r["b"])
        colour = GREAT_RIVER if river == 2 else RIVER if river == 1 else COAST if coast else LAND
        d.rectangle([x - cell / 2, y - cell / 2, x + cell / 2, y + cell / 2], fill=colour)
    for r in rows:
        if r["kind"] == "quarter":
            x, y = px(r)
            d.rectangle([x - cell / 2, y - cell / 2, x + cell / 2, y + cell / 2], fill=QUARTER)
    for r in rows:
        if r["kind"] == "ruin":
            x, y = px(r)
            s = cell / 2
            d.line([x - s, y - s, x + s, y + s], fill=RUIN, width=1)
            d.line([x - s, y + s, x + s, y - s], fill=RUIN, width=1)
    places = [r for r in rows if r["kind"] == "place"]
    for r in places:
        if int(r["a"]) < 3:
            x, y = px(r)
            d.ellipse([x - 1, y - 1, x + 1, y + 1], fill=VILLAGE)
    counts = {}
    for rank in (3, 4, 5):  # larger places drawn last, on top
        name, colour, size = RANKS[rank]
        for r in places:
            if int(r["a"]) != rank:
                continue
            counts[rank] = counts.get(rank, 0) + 1
            x, y = px(r)
            d.ellipse([x - size, y - size, x + size, y + size], fill=colour, outline=(0, 0, 0))
    villages = sum(1 for r in places if int(r["a"]) < 3)
    legend = f"{title}   villages {villages} (grey dots)"
    for rank in (3, 4, 5):
        legend += f"   {RANKS[rank][0]} {counts.get(rank, 0)}"
    d.text((20, 15), legend, fill=(255, 255, 255))
    d.text((20, 40), "light blue: river   dark blue: great river (>= 50 km3)   sand: coast   orange cells: footprints   x: quarters left as ruins",
           fill=(255, 255, 255))
    d.text((20, 60), "orange: town   red: city   purple: great city", fill=(255, 255, 255))
    img.save(out)
    print(out, img.size)


if __name__ == "__main__":
    main()

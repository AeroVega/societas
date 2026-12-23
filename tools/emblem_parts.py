"""Cuts the title's emblem into the parts it is put together from in the splash (docs/opening.md).

    py -3.12 tools/emblem_parts.py [preview.png]

Reads game/assets/branding/emblem.png (tools/brand_assets.py makes it) and writes beside it:

    emblem_ids.png    which part each pixel belongs to (red + 256 x green); blue: what is
                      under the hills' edge, where a planet that has set is hidden
    emblem_flow.png   red: when the ground appears; green: how far down the river; blue: how
                      far from its banks
    emblem_arcs.png   the three orbits alone, whole: without their planets, and carried on
                      behind the tree, the bushes and the hills
    emblem_parts.json the parts: where each one hangs, and the tree's branches

Not one pixel of the emblem is redrawn: the parts only say which pixels move together. The
places below were read off the picture, so a new emblem needs new ones.
"""
import heapq
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent.parent / "game" / "assets" / "branding"
LAND, RIVER, WOOD, ARC, FIRST_PART = 1, 2, 3, 4, 16

# The hills' upper edge, from the left tip to the right one.
RIM = [(54, 711), (80, 692), (100, 679), (122, 666), (160, 649), (200, 638), (240, 634), (300, 630), (350, 630), (400, 634),
       (440, 638), (480, 645), (500, 648), (505, 643), (520, 636), (540, 632), (560, 626), (590, 618), (620, 613), (650, 610),
       (700, 610), (740, 612), (780, 616), (820, 621), (860, 631), (900, 643), (940, 659), (980, 681), (1000, 697), (1022, 716)]
# The river, banks and all.
WATER = [(545, 631), (520, 636), (505, 643), (499, 650), (510, 657), (540, 665), (565, 673), (582, 680), (575, 687), (550, 692), (520, 695),
         (480, 698), (440, 703), (400, 710), (370, 718), (340, 733), (310, 752), (296, 762), (560, 762), (545, 740), (520, 741), (500, 738),
         (484, 733), (489, 729), (520, 722), (570, 719), (610, 713), (640, 704), (660, 692), (664, 682), (656, 669), (630, 660), (600, 655),
         (560, 652), (530, 652), (521, 648), (524, 641), (545, 634)]
SPRING = (518, 641)
# The crown's outline, leaves and the gaps between them.
CROWN = [(86, 508), (86, 468), (105, 455), (106, 443), (125, 430), (134, 425), (125, 413), (127, 397), (150, 395), (156, 392), (152, 385),
         (158, 375), (167, 370), (166, 360), (180, 355), (198, 352), (202, 345), (202, 336), (225, 334), (236, 341), (248, 330), (235, 319),
         (237, 310), (262, 303), (276, 311), (274, 295), (290, 295), (299, 299), (298, 284), (315, 280), (327, 287), (340, 279), (356, 281),
         (356, 295), (369, 299), (366, 312), (376, 310), (377, 299), (388, 295), (398, 303), (405, 301), (427, 299), (427, 312), (437, 320),
         (432, 330), (440, 324), (445, 317), (462, 315), (483, 328), (476, 338), (490, 339), (502, 343), (515, 353), (509, 365), (516, 387),
         (508, 388), (525, 389), (545, 400), (550, 408), (540, 415), (545, 425), (565, 418), (588, 435), (579, 445), (594, 470), (584, 475),
         (590, 507), (563, 507), (556, 526), (518, 526), (518, 532), (502, 549), (470, 542), (459, 550), (420, 548), (380, 530), (300, 530),
         (215, 566), (180, 566), (155, 556), (155, 536), (114, 533), (110, 512)]
# The tree's wood: where each branch leaves another (its number in this list, and the point
# nearest to its start), then its points with the half width of the wood there.
BRANCHES = [
    (-1, [(334, 634, 104), (334, 622, 78), (334, 606, 54), (333, 590, 39), (333, 572, 33), (333, 552, 34), (335, 530, 38), (337, 508, 30)]),
    (0, [(322, 532, 24), (306, 514, 17), (284, 506, 12), (262, 503, 10), (244, 503, 9), (226, 510, 7), (209, 514, 6), (192, 505, 5), (166, 499, 4), (150, 491, 4), (137, 490, 3)]),  # left, low
    (0, [(334, 506, 24), (322, 484, 17), (302, 472, 12), (282, 470, 9), (262, 461, 8), (240, 459, 7), (216, 463, 5), (200, 458, 4), (183, 445, 3)]),                                 # left, high
    (0, [(338, 506, 22), (339, 478, 13), (341, 452, 11), (339, 432, 9), (332, 415, 6), (330, 397, 5), (333, 376, 4), (334, 352, 3)]),                                                  # up the middle
    (3, [(344, 450, 11), (360, 436, 9), (378, 427, 7), (391, 411, 6), (404, 397, 5), (411, 384, 4), (422, 370, 3), (440, 349, 3), (462, 334, 3)]),                                       # up and right
    (0, [(344, 524, 24), (362, 508, 17), (378, 491, 14), (393, 474, 11), (411, 466, 9), (435, 463, 8), (450, 467, 7), (465, 471, 6), (484, 468, 5), (502, 465, 4), (517, 455, 4), (536, 448, 3), (552, 439, 3)]),  # right, high
    (0, [(348, 532, 22), (368, 508, 14), (390, 501, 9), (411, 503, 8), (430, 505, 7), (450, 500, 6), (463, 494, 5), (476, 488, 4), (496, 485, 4), (512, 479, 3)]),                       # right, low
    (3, [(336, 426, 7), (318, 423, 6), (302, 413, 5), (284, 405, 4), (262, 395, 4), (240, 379, 3), (229, 360, 3)]),
    (2, [(224, 460, 5), (210, 445, 4), (200, 430, 3)]),
    (2, [(266, 461, 6), (255, 446, 4), (245, 430, 3)]),
    (2, [(314, 474, 9), (306, 452, 7), (292, 437, 5), (280, 428, 3)]),
    (1, [(258, 502, 6), (244, 486, 4), (232, 479, 4), (214, 480, 3)]),
    (1, [(290, 504, 7), (277, 488, 5), (262, 484, 4), (246, 486, 3)]),
    (1, [(207, 515, 3), (194, 532, 3)]),
    (1, [(256, 510, 4), (240, 522, 3)]),
    (7, [(303, 414, 4), (297, 398, 4), (281, 384, 3)]),
    (3, [(330, 399, 4), (321, 384, 3), (307, 372, 3), (292, 361, 3)]),
    (16, [(321, 384, 3), (308, 352, 3), (302, 334, 3), (300, 316, 3)]),
    (4, [(387, 416, 5), (384, 399, 4), (380, 388, 3)]),
    (4, [(395, 407, 4), (399, 390, 3)]),
    (4, [(377, 431, 6), (400, 430, 5), (413, 420, 4), (428, 407, 3)]),
    (4, [(364, 432, 5), (369, 414, 4)]),
    (4, [(406, 393, 4), (401, 370, 3), (389, 345, 3), (385, 322, 3)]),
    (5, [(440, 462, 7), (448, 449, 6), (462, 442, 5), (481, 442, 4), (502, 434, 3)]),
    (23, [(462, 440, 4), (476, 422, 4), (492, 404, 3)]),
    (5, [(411, 463, 5), (419, 444, 3)]),
    (5, [(500, 467, 3), (513, 472, 3), (526, 480, 3), (536, 491, 3)]),
    (6, [(420, 511, 4), (435, 522, 3), (446, 536, 3)]),
    (6, [(462, 499, 4), (476, 510, 3), (489, 521, 3)]),
    (6, [(401, 498, 5), (416, 487, 4)]),
    (6, [(440, 500, 4), (451, 484, 3)]),
    (3, [(335, 362, 3), (328, 330, 3), (334, 300, 3)]),
]
# The two houses: walls and roofs come apart into their stones and tiles, the rest is whole.
HOUSES = [
    {"wall": [[(589, 564), (656, 566), (656, 620), (589, 624)], [(655, 568), (682, 533), (709, 568), (709, 618), (655, 618)]],
     "roof": [[(581, 571), (613, 529), (660, 527), (684, 527), (715, 568), (708, 572), (683, 540), (657, 571)]],
     "chimney": [[(657, 512), (683, 512), (683, 530), (673, 540), (659, 540)]],
     "fit": [[(602, 577), (622, 577), (622, 603), (602, 603)], [(627, 577), (649, 577), (649, 618), (627, 618)], [(669, 565), (693, 565), (693, 595), (669, 595)]]},
    {"wall": [[(716, 546), (820, 547), (820, 624), (716, 620)], [(819, 550), (857, 498), (895, 550), (895, 628), (819, 628)]],
     "roof": [[(706, 552), (746, 495), (820, 492), (859, 491), (901, 548), (893, 554), (857, 505), (823, 553)]],
     "chimney": [[(817, 472), (849, 472), (849, 491), (839, 509), (819, 509)]],
     "fit": [[(735, 557), (765, 557), (765, 594), (735, 594)], [(773, 563), (806, 563), (806, 624), (773, 624)], [(841, 554), (871, 554), (871, 593), (841, 593)]]},
]
# Bushes and tufts: their outlines, and where the wind of their growing comes from (the ground).
BUSHES = [[(532, 636), (532, 612), (548, 592), (570, 580), (590, 584), (590, 626)],
          [(692, 616), (700, 600), (706, 574), (718, 574), (718, 588), (732, 594), (744, 606), (756, 618)],
          [(818, 630), (826, 604), (846, 596), (880, 598), (894, 592), (898, 604), (914, 602), (932, 622), (932, 664), (890, 646)],
          [(160, 654), (178, 622), (200, 612), (222, 606), (246, 602), (262, 616), (236, 634)],
          [(404, 616), (420, 606), (430, 600), (452, 612), (476, 620), (502, 650), (440, 640)]]
# The planets: middle and radius, outer orbit first.
PLANETS = [((741.0, 61.0), 48.5), ((310.3, 214.0), 18.5), ((727.0, 305.3), 18.5)]


def mask(size, polygons) -> np.ndarray:
    im = Image.new("L", size, 0)
    d = ImageDraw.Draw(im)
    for p in polygons:
        d.polygon(p, fill=255, outline=255)
    return np.asarray(im) > 0


def blur(x: np.ndarray, sigma: float) -> np.ndarray:
    r = int(sigma * 3 + 1)
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2)
    k /= k.sum()
    x = np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid"), 0, x)
    return np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid"), 1, x)


def pieces(region: np.ndarray, light: np.ndarray, sigma: float, least: int) -> np.ndarray:
    """Cuts a region where the engraving has its own dark lines: every bright spot of the
    blurred picture fills outward until it meets the next (a watershed), and scraps join the
    neighbour they touch most. Returns 0 outside, then 1, 2, ..."""
    h, w = region.shape
    f = blur(np.where(region, light, 0.0), sigma)
    around = [(-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)]
    top = region.copy()
    for dy, dx in around:
        top &= f >= np.roll(np.roll(f, -dy, 0), -dx, 1)
    label = np.zeros((h, w), np.int32)
    heap = []
    n = 0
    for y, x in zip(*np.nonzero(top)):
        if label[y, x]:
            continue
        n += 1
        label[y, x] = n
        heapq.heappush(heap, (-f[y, x], n, y, x))
    while True:
        while heap:
            _, k, y, x = heapq.heappop(heap)
            for dy, dx in around[:4]:
                v, u = y + dy, x + dx
                if 0 <= v < h and 0 <= u < w and region[v, u] and not label[v, u]:
                    label[v, u] = k
                    heapq.heappush(heap, (-min(f[v, u], f[y, x]), k, v, u))
        left = np.argwhere(region & (label == 0))   # an island without a bright spot of its own
        if not len(left):
            break
        n += 1
        y, x = left[0]
        label[y, x] = n
        heapq.heappush(heap, (0.0, n, y, x))
    while True:
        sizes = np.bincount(label.ravel(), minlength=n + 1)
        small = [k for k in range(1, n + 1) if 0 < sizes[k] < least]
        merged = False
        for k in sorted(small, key=lambda k: sizes[k]):
            ys, xs = np.nonzero(label == k)
            touch = {}
            for dy, dx in around[:4]:
                for m in label[np.clip(ys + dy, 0, h - 1), np.clip(xs + dx, 0, w - 1)]:
                    if m and m != k:
                        touch[m] = touch.get(m, 0) + 1
            if touch:
                label[ys, xs] = max(touch, key=touch.get)
                merged = True
        if not merged:
            break
    out = np.zeros_like(label)
    for i, k in enumerate(np.unique(label[label > 0])):
        out[label == k] = i + 1
    return out


def fit_orbit(xs, ys):
    """The ellipse with level axes through some points: middle, half width, half height."""
    a = np.column_stack([xs ** 2, xs, ys ** 2, ys])
    p, q, r, s = np.linalg.lstsq(a, np.ones(len(xs)), rcond=None)[0]
    cx, cy = -q / (2 * p), -s / (2 * r)
    k = 1 + p * cx * cx + r * cy * cy
    return cx, cy, np.sqrt(k / p), np.sqrt(k / r)


def orbits(pic, alpha, free, below, rim):
    """Fits the three orbits and draws each one whole. Returns each one's ellipse with how far the
    line strays outside it, every 5 degrees from -40 to 220, and the picture of them. `free` marks the
    pixels where nothing stands before them, `below` the ground."""
    h, w = alpha.shape
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    rings, whole = [], np.zeros((h, w, 4))
    for i, guess in enumerate([(532, 467, 452, 435), (520, 507, 388, 361), (540, 480, 290, 242)]):
        cx, cy, a, b = guess
        for wide in (22, 14, 9, 8, 8):
            off = (np.hypot((xx - cx) / a, (yy - cy) / b) - 1) * (a + b) / 2
            on = free & (np.abs(off) < wide) & (alpha > 0.5)
            cx, cy, a, b = fit_orbit(xx[on], yy[on])
        size = (a + b) / 2
        turn = np.arctan2((cy - yy) / b, (xx - cx) / a)
        off = (np.hypot((xx - cx) / a, (yy - cy) / b) - 1) * size
        # Unrolled along its own line: 0.1 degree by a quarter pixel, premultiplied. The line is not
        # quite an ellipse, so how far it strays is measured where it is seen and carried across
        # what hides it.
        angles = np.radians(np.arange(-40, 220.05, 0.1))
        depths = np.arange(-12, 12.01, 0.25)
        pre = np.dstack([pic * alpha[..., None], alpha])

        def unroll(stray, deep):
            r = 1 + (stray[:, None] + deep[None, :]) / size
            px, py = cx + a * np.cos(angles)[:, None] * r, cy - b * np.sin(angles)[:, None] * r
            x0, y0 = np.clip(np.floor(px).astype(int), 0, w - 2), np.clip(np.floor(py).astype(int), 0, h - 2)
            fx, fy = np.clip(px - x0, 0, 1)[..., None], np.clip(py - y0, 0, 1)[..., None]
            strip = (pre[y0, x0] * (1 - fx) + pre[y0, x0 + 1] * fx) * (1 - fy) + (pre[y0 + 1, x0] * (1 - fx) + pre[y0 + 1, x0 + 1] * fx) * fy
            return strip, free[y0, x0] & free[y0 + 1, x0 + 1], (px >= 0) & (px < w) & (py >= 0) & (py < h)

        wide = np.arange(-22, 22.01, 0.25)
        strip, clear, _ = unroll(np.zeros(len(angles)), wide)
        ink = strip[..., 3] * clear
        stray = (ink * wide).sum(1) / np.maximum(ink.sum(1), 1e-6)
        found = (ink.sum(1) > 3) & (np.where(ink > 0.3, clear, True).all(1))
        for _ in range(2):   # the parts of it that are wholly in sight
            _, clear, inside = unroll(np.where(found, stray, 0), np.arange(-9, 9.01, 0.5))
            found &= (clear & inside).all(1)
        if i == 2:
            join = np.nonzero(found)[0].max() - 25
            found[join + 1:] = False
        known = np.nonzero(found)[0]
        smooth = np.interp(np.arange(len(angles)), known, stray[known])
        for lo, hi in zip(known[:-1], known[1:]):
            if hi - lo < 12:
                continue
            m0, m1 = (np.polyfit(np.arange(60), stray[lo - 59:lo + 1], 1)[0], np.polyfit(np.arange(60), stray[hi:hi + 60], 1)[0])
            u = (np.arange(lo, hi + 1) - lo) / (hi - lo)
            smooth[lo:hi + 1] = ((1 + 2 * u) * (1 - u) ** 2 * stray[lo] + u * (1 - u) ** 2 * m0 * (hi - lo)
                                 + u * u * (3 - 2 * u) * stray[hi] + u * u * (u - 1) * m1 * (hi - lo))
        strip = unroll(smooth, depths)[0]
        for lo, hi in zip(known[:-1], known[1:]):
            if hi - lo < 2:
                continue
            u = ((np.arange(lo + 1, hi) - lo) / (hi - lo))[:, None, None]
            strip[lo + 1:hi] = strip[lo - 12:lo].mean(0) * (1 - u) + strip[hi + 1:hi + 13].mean(0) * u
        strip[:known[0]] = strip[known[0]:known[0] + 12].mean(0)
        strip[known[-1] + 1:] = strip[known[-1] - 12:known[-1]].mean(0)
        if i == 2:   # the inner one thins to a point at the right: at the left too, behind the leaves
            on = np.arange(len(angles) - join)
            lean = np.polyfit(np.arange(-150, 1), stray[join - 150:join + 1], 1)[0]
            smooth[join:] = stray[join - 20:join].mean() + lean * 60 * (1 - np.exp(-(on + 10) / 60))
            strip[join:] = strip[join - 12:join].mean(0) * (np.clip(1 - on / 240, 0, 1) ** 0.7)[:, None, None]
        rings.append(((cx, cy, a, b), smooth[::50]))
        turn = np.where(turn < np.radians(-90), turn + 2 * np.pi, turn)
        at = np.clip((np.degrees(turn) + 40) * 10, 0, len(angles) - 1.001)
        i0 = at.astype(int)
        off = off - (smooth[i0] + (smooth[i0 + 1] - smooth[i0]) * (at - i0))
        dep = np.clip((off + 12) * 4, 0, len(depths) - 1.001)
        j0 = dep.astype(int)
        u, v = (at - i0)[..., None], (dep - j0)[..., None]
        ring = (strip[i0, j0] * (1 - u) + strip[i0 + 1, j0] * u) * (1 - v) + (strip[i0, j0 + 1] * (1 - u) + strip[i0 + 1, j0 + 1] * u) * v
        near = np.abs(off) < 11.5
        shown = np.where((free & near)[..., None], pre, ring * near[..., None])
        shown[below | (yy >= rim)] = 0
        if i == 2:
            shown[(turn < np.radians(31)) | (turn > np.radians(149))] = 0
        whole = shown + whole * (1 - shown[..., 3:])
    return rings, whole


def main() -> None:
    image = Image.open(HERE / "emblem.png").convert("RGBA")
    size = image.size
    w, h = size
    pic = np.asarray(image).astype(float) / 255.0
    pic, alpha = pic[..., :3], pic[..., 3]
    light = pic @ np.array([0.35, 0.5, 0.15]) * alpha
    yy, xx = np.mgrid[0:h, 0:w]
    inked = alpha > 0.02

    ground = mask(size, [RIM + [(w, 775), (0, 775)]]) & (yy < 775)
    water = mask(size, [WATER])
    crown = mask(size, [CROWN])
    named = yy >= 775
    planet = [np.hypot(xx - c[0], yy - c[1]) <= r for c, r in PLANETS]

    nodes = []         # the tree's joints: x, y, half width, parent, length of wood from the root
    links = []         # stretches of wood, joint to joint
    starts = []
    wood = np.zeros((h, w), bool)
    for parent, points in BRANCHES:
        first = len(nodes)
        starts.append(first)
        for k, (x, y, r) in enumerate(points):
            if k:
                before = len(nodes) - 1
            elif parent < 0:
                before = -1
            else:   # it leaves the nearest joint of the branch it grows from
                own = [n for n in range(starts[parent], starts[parent] + len(BRANCHES[parent][1]))]
                before = min(own, key=lambda n: np.hypot(nodes[n][0] - x, nodes[n][1] - y))
            along = 0.0 if before < 0 else nodes[before][4] + np.hypot(nodes[before][0] - x, nodes[before][1] - y)
            nodes.append([x, y, r, before, along])
            if k:
                links.append([len(nodes) - 2, len(nodes) - 1])
                x0, y0, r0 = points[k - 1]
                u = np.clip(((xx - x0) * (x - x0) + (yy - y0) * (y - y0)) / max((x - x0) ** 2 + (y - y0) ** 2, 1), 0, 1)
                wood |= np.hypot(xx - x0 - u * (x - x0), yy - y0 - u * (y - y0)) <= r0 + (r - r0) * u
    trunk = mask(size, [[(196, 646), (250, 612), (286, 600), (304, 580), (304, 545), (290, 525), (330, 480), (352, 480), (384, 512), (362, 545), (362, 580), (386, 604), (430, 618), (484, 652)]])
    wood = (wood | trunk) & inked & ~ground

    ids = np.zeros((h, w), np.int32)
    ids[inked & ~named] = ARC
    parts = []

    def add(kind, where, **more):
        ys, xs = np.nonzero(where)
        if not len(ys):
            return
        ids[where] = FIRST_PART + len(parts)
        parts.append({"kind": kind, "box": [int(xs.min()) - 2, int(ys.min()) - 2, int(xs.max()) + 3, int(ys.max()) + 3], "middle": [round(float(xs.mean()), 1), round(float(ys.mean()), 1)], **more})

    # Leaves: each hangs from the joint of the wood nearest to it.
    leafy = crown & inked & ~wood & ~ground
    label = pieces(leafy, light, 2.6, 60)
    ids[wood] = WOOD
    joints = np.array([n[:2] for n in nodes], float)
    for k in range(1, label.max() + 1):
        where = label == k
        ys, xs = np.nonzero(where)
        mid = np.array([xs.mean(), ys.mean()])
        # Nearest, and rather one nearer to the trunk than one past the leaf.
        far = np.hypot(*(joints - mid).T)
        reach = far + 0.10 * np.array([n[4] for n in nodes])
        joint = int(np.argmin(np.where(np.arange(len(nodes)) < 5, 1e9, reach)))
        edge = np.hypot(xs - joints[joint][0], ys - joints[joint][1])
        stem = np.argmin(edge)
        add("leaf", where, joint=joint, stem=[int(xs[stem]), int(ys[stem])], light=round(float(light[where].mean()), 3))
    for i, bush in enumerate(BUSHES):
        where = mask(size, [bush]) & inked & ~ground & ~wood
        for house in HOUSES:   # what stands before a wall is still the bush
            for group in ("roof", "chimney"):
                where &= ~mask(size, house[group])
        if i == 0:
            where &= xx < 591
        label = pieces(where, light, 2.4, 70)
        for k in range(1, label.max() + 1):
            part = label == k
            ys, xs = np.nonzero(part)
            low = int(np.argmax(ys))
            add("bush", part, bush=i, stem=[int(xs[low]), int(ys[low])])
    bushes = ids >= FIRST_PART

    # The houses, from the ground up.
    for i, house in enumerate(HOUSES):
        fit = mask(size, house["fit"])
        chimney = mask(size, house["chimney"])
        roof = mask(size, house["roof"]) & ~chimney
        wall = mask(size, house["wall"]) & ~roof & ~chimney & ~fit
        for kind, where, sigma, least in [("stone", wall, 1.5, 24), ("tile", roof, 1.4, 22), ("brick", chimney, 1.6, 26)]:
            label = pieces(where & inked & ~ground & ~bushes, light, sigma, least)
            for k in range(1, label.max() + 1):
                add(kind, label == k, house=i)
        for k, polygon in enumerate(house["fit"]):
            add("door" if k == 1 else "window", mask(size, [polygon]) & inked & ~ground & ~bushes, house=i)

    for i, on in enumerate(planet):
        ids[on & inked] = 5 + i
    ids[ground & inked] = LAND
    ids[water & inked] = RIVER
    # The name, letter by letter.
    columns = np.nonzero((named & (alpha > 0.05)).any(axis=0))[0]
    for run in np.split(columns, np.nonzero(np.diff(columns) > 6)[0] + 1):
        add("letter", named & (xx >= run[0] - 3) & (xx <= run[-1] + 3) & (alpha > 0))

    # The ground: from the middle outward along the edge, and down into the engraving.
    rim = np.interp(np.arange(w), [p[0] for p in RIM], [p[1] for p in RIM])
    order = 0.72 * np.abs(xx - 520) / 480 + 0.28 * np.clip((yy - rim[None, :]) / 95, 0, 1)
    # The river: how far the water has to run from its spring, and how near it is to a bank.
    run = np.full((h, w), np.inf)
    run[SPRING[1], SPRING[0]] = 0
    heap = [(0.0, SPRING[1], SPRING[0])]
    while heap:
        d, y, x = heapq.heappop(heap)
        if d > run[y, x]:
            continue
        for dy, dx in [(-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)]:
            v, u = y + dy, x + dx
            if 0 <= v < h and 0 <= u < w and water[v, u] and d + np.hypot(dy, dx) < run[v, u]:
                run[v, u] = d + np.hypot(dy, dx)
                heapq.heappush(heap, (run[v, u], v, u))
    longest = run[np.isfinite(run)].max()
    deep = blur(water.astype(float), 5.0)
    down = np.where(np.isfinite(run), run / longest, 0)
    # Carried a little past the banks, so that filtering reads no edge.
    for _ in range(4):
        grown = np.max([np.roll(down, s, a) for s in (-1, 1) for a in (0, 1)], axis=0)
        down = np.where(water | (down > 0), down, grown)

    solid = inked & ~named
    front = (ids >= FIRST_PART) | (ids == WOOD) | (ids == LAND) | (ids == RIVER) | (ids == 5) | (ids == 6) | (ids == 7)
    hide = front | crown
    grown = hide.copy()
    for dy in range(-3, 4):
        for dx in range(-3, 4):
            grown |= np.roll(np.roll(hide, dy, 0), dx, 1)
    for c, r in PLANETS:   # and the shade each planet lays on its orbit
        grown |= np.hypot(xx - c[0], yy - c[1]) < r + 8
    rings, whole = orbits(pic, alpha, ~grown & ~named, ground, rim)
    a = whole[..., 3:]
    colour = np.where(a > 1e-3, whole[..., :3] / np.maximum(a, 1e-3), np.array([0.62, 0.43, 0.15]))
    Image.fromarray((np.dstack([colour, a]).clip(0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(HERE / "emblem_arcs.png", optimize=True)

    out = np.zeros((h, w, 3), np.uint8)
    out[..., 0], out[..., 1] = ids & 255, ids >> 8
    out[..., 2] = np.where(yy >= rim, 255, 0)
    Image.fromarray(out).save(HERE / "emblem_ids.png", optimize=True)
    flow = np.dstack([order, down, np.clip(deep * 2 - 1, 0, 1)]).clip(0, 1)
    Image.fromarray((flow * 255 + 0.5).astype(np.uint8)).save(HERE / "emblem_flow.png", optimize=True)
    planets = []
    for i, (c, r) in enumerate(PLANETS):
        cx, cy, ra, rb = rings[i][0]
        planets.append({"at": list(c), "radius": r, "angle": round(float(np.arctan2((cy - c[1]) / rb, (c[0] - cx) / ra)), 4)})
    data = {"size": [w, h], "first": FIRST_PART, "rings": [[round(float(v), 2) for v in r] for r, _ in rings],
            "stray": [[round(float(v), 1) for v in off] for _, off in rings], "planets": planets,
            "nodes": [[x, y, r, p, round(float(s), 1)] for x, y, r, p, s in nodes], "links": links, "parts": parts}
    (HERE / "emblem_parts.json").write_text(json.dumps(data, separators=(",", ":")).replace('{"kind"', '\n{"kind"') + "\n", encoding="utf-8", newline="\n")
    count = {}
    for p in parts:
        count[p["kind"]] = count.get(p["kind"], 0) + 1
    print("parts", len(parts), count, "joints", len(nodes), "rings", data["rings"])

    if len(sys.argv) > 1:
        rng = np.random.default_rng(5)
        tint = rng.uniform(0.35, 1.0, (FIRST_PART + len(parts), 3))
        tint[:8] = [(0, 0, 0), (.2, .6, .2), (.2, .4, 1), (1, .3, .3), (.8, .8, .2), (1, 0, 1), (1, 0, 1), (1, 0, 1)]
        view = tint[ids] * (0.35 + 0.9 * light[..., None]) * inked[..., None]
        arcs = whole[..., :3]
        both = np.concatenate([view, arcs], axis=0)
        Image.fromarray((both.clip(0, 1) * 255).astype(np.uint8)).save(sys.argv[1])


if __name__ == "__main__":
    main()

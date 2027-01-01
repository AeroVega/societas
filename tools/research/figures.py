"""Statistics and pictures for a campaign's report (docs/research-station.md): plain functions, no state.

Every statistic is over worlds, one value a world. Nothing is assumed about how worlds are spread: the
intervals come from ranks and counts, so the same results always give the same report.
"""
import html
import json
import math


# --- Statistics ---------------------------------------------------------------------------------------

def quantile(values, q):
    """The q-th quantile of numbers, between neighbours in a straight line."""
    values = sorted(values)
    if not values:
        return None
    at = q * (len(values) - 1)
    low = math.floor(at)
    high = min(low + 1, len(values) - 1)
    return values[low] + (values[high] - values[low]) * (at - low)


def median(values):
    return quantile(values, 0.5)


def median_interval(values):
    """At least 95% sure to hold the median of all worlds of this kind, from ranks. None below six worlds."""
    values, n = sorted(values), len(values)
    if n < 6:
        return None
    tail, k = 0.0, 0
    while tail + math.comb(n, k) / 2**n <= 0.025:
        tail += math.comb(n, k) / 2**n
        k += 1
    return values[k - 1], values[n - k]


def share_interval(hits, n):
    """Wilson's 95% interval for a share of worlds."""
    if not n:
        return None
    z = 1.959964
    p, d = hits / n, 1 + z * z / n
    mid, half = (p + z * z / (2 * n)) / d, z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / d
    return max(0.0, mid - half), min(1.0, mid + half)


def reached_by(times, quantiles=(0.25, 0.5, 0.75)):
    """For [(year reached or None, year watched to)]: the years by which these shares of worlds got there, allowing
    for worlds watched for less time (Kaplan and Meier's estimate). None where the watch ended first, or where fewer
    than a fifth of the worlds were still watched: the last one or two would otherwise speak for all."""
    events = sorted({t for t, _ in times if t is not None})
    left, out = 1.0, [None] * len(quantiles)
    for year in events:
        at_risk = sum(1 for t, w in times if (t if t is not None else w) >= year)
        if 5 * sum(1 for _, w in times if w >= year) < len(times):
            break
        left *= 1 - sum(1 for t, _ in times if t == year) / at_risk
        for i, q in enumerate(quantiles):
            if out[i] is None and 1 - left >= q - 1e-9:
                out[i] = year
    return out


# --- Words --------------------------------------------------------------------------------------------

def esc(text):
    return html.escape(str(text), quote=True)


def num(v, unit=""):
    """A number a person can read: 1.2 M, 48 k, 0.31, or a share as a percentage."""
    if v is None:
        return "–"
    if isinstance(v, bool):
        return "yes" if v else "no"
    if unit.startswith("share"):
        p = v * 100
        return f"{p:.0f}%" if p == 0 or 10 <= p <= 100 else f"{p:.1f}%" if p >= 0.1 else "<0.1%"
    a = abs(v)
    if a >= 1e6:
        return f"{v / 1e6:.3g} M"
    if a >= 1e4:
        return f"{v / 1e3:.3g} k"
    if a >= 1000:
        return f"{v:,.0f}"
    if a >= 100 or v == int(v):
        return f"{v:.0f}"
    return f"{v:.2g}" if a < 1 else f"{v:.3g}"


def table(head, rows, right=()):
    """An HTML table. `right`: the columns of numbers. Cells are text unless they come as Raw."""
    cls = [' class="n"' if i in right else "" for i in range(len(head))]
    out = ["<div class=\"scroll\"><table><thead><tr>", *(f"<th{c}>{esc(h)}</th>" for h, c in zip(head, cls)), "</tr></thead><tbody>"]
    for row in rows:
        out.append("<tr>" + "".join(f"<td{c}>{v if isinstance(v, Raw) else esc('–' if v is None else v)}</td>"
                                    for v, c in zip(row, cls)) + "</tr>")
    return "".join(out) + "</tbody></table></div>"


class Raw(str):
    """HTML made here, not to be escaped again."""


# --- Pictures -----------------------------------------------------------------------------------------

def ticks(low, high, most=5):
    """Round steps over a range."""
    span = high - low
    if span <= 0:
        return [low]
    step = 10 ** math.floor(math.log10(span / most))
    step *= next(m for m in (1, 2, 5, 10) if span / (step * m) <= most)
    first = math.ceil(low / step - 1e-9)
    return [round(i * step, 10) for i in range(first, math.floor(high / step + 1e-9) + 1)]


class Axis:
    def __init__(self, low, high, a, b, log=False):
        self.low, self.high, self.a, self.b, self.log = low, high, a, b, log

    def __call__(self, v):
        if self.log:
            v = max(v, self.low)
            return self.a + (self.b - self.a) * math.log(v / self.low) / math.log(self.high / self.low)
        return self.a + (self.b - self.a) * (v - self.low) / ((self.high - self.low) or 1)

    def ticks(self, most=5):
        if not self.log:
            return ticks(self.low, self.high, most)
        first, last = math.ceil(math.log10(self.low) - 1e-9), math.floor(math.log10(self.high) + 1e-9)
        return [10**e for e in range(first, last + 1)]


def svg(w, h, body, points=(), label=""):
    """A drawing. `points`: (x, y, seed, words) for the pointer to find."""
    data = f" data-points='{esc(json.dumps([[round(x, 1), round(y, 1), s, t] for x, y, s, t in points], separators=(',', ':')))}'" if points else ""
    return f'<svg viewBox="0 0 {w} {h}" role="img" aria-label="{esc(label)}"{data}>{"".join(body)}</svg>'


def text(x, y, words, cls="", anchor="start"):
    return f'<text x="{x:.1f}" y="{y:.1f}" class="{cls}" text-anchor="{anchor}">{esc(words)}</text>'


def frame(x, y, w, h, unit, x_name="Year"):
    """Grid, tick labels and axis names."""
    out = []
    for t in y.ticks(4):
        out += [f'<line class="grid" x1="{x.a}" x2="{x.b}" y1="{y(t):.1f}" y2="{y(t):.1f}"/>', text(x.a - 7, y(t) + 4, num(t, unit), "tick", "end")]
    for t in x.ticks(6):
        out.append(text(x(t), y.a + 17, f"{t:,.0f}", "tick", "middle"))
    out += [f'<line class="axis" x1="{x.a}" x2="{x.b}" y1="{y.a}" y2="{y.a}"/>', text(x.b, y.a + 32, x_name, "tick", "end")]
    return out


def lines(series, unit="", log=False, high=None, end=None, whole=0.9, w=520, h=270, marks=()):
    """One thin line a world, and the median of the worlds while `whole` of them are still measured.
    `series`: {seed: [(year, value)]}. `marks`: (value, words) for a reference line."""
    every = [v for line in series.values() for _, v in line if v is not None]
    top = high or max([*every, *(m for m, _ in marks)], default=1) or 1
    low = 1
    if log:
        low = 10 ** math.floor(math.log10(max(min((v for v in every if v > 0), default=1), 1e-6)))
        top = high or max(low * 10, 10 ** math.ceil(math.log10(top) - 0.02))
    end = end or max((line[-1][0] for line in series.values() if line), default=1)
    x, y = Axis(0, end, 56, w - 62), Axis(low if log else 0, top, h - 42, 14, log)
    body, points = frame(x, y, w, h, unit), []
    for seed, line in series.items():
        line = [(t, v) for t, v in line if v is not None and (v > 0 or not log)]  # (a log scale has no 0)
        if not line:
            continue
        path = "M" + "L".join(f"{x(t):.1f} {y(v):.1f}" for t, v in line)
        t, v = line[-1]
        body.append(f'<path class="world" data-seed="{seed}" d="{path}"/><circle class="end" data-seed="{seed}" cx="{x(t):.1f}" cy="{y(v):.1f}" r="2"/>')
        points += [(x(t), y(v), seed, f"World {seed}, year {t}: {num(v, unit)}") for t, v in line]
    years = sorted({t for line in series.values() for t, _ in line})
    mid = []
    for t in years:
        now = [v for line in series.values() for u, v in line if u == t and v is not None]
        if len(now) >= whole * len(series) and now and (median(now) > 0 or not log):
            mid.append((t, median(now)))
    if len(mid) > 1:
        path = "M" + "L".join(f"{x(t):.1f} {y(v):.1f}" for t, v in mid)
        body += [f'<path class="halo" d="{path}"/><path class="median" d="{path}"/>',
                 text(x(mid[-1][0]) + 6, y(mid[-1][1]) + 4, "median", "direct")]
    for v, words in marks:
        body += [f'<line class="mark" x1="{x.a}" x2="{x.b}" y1="{y(v):.1f}" y2="{y(v):.1f}"/>', text(x.a + 4, y(v) - 5, words, "direct")]
    return svg(w, h, body, points, "One line for each world, with their median")


def strip(rows, end, w=1060, row_h=24, unit_name="Year"):
    """A row of dots each: (name, {seed: year or None}, words on the right, band (low, high) or None, median)."""
    left, right = 300, 150
    x = Axis(0, end, left, w - right)
    h = row_h * len(rows) + 40
    body, points = [], []
    for t in x.ticks(8):
        body += [f'<line class="grid" x1="{x(t):.1f}" x2="{x(t):.1f}" y1="6" y2="{h - 32}"/>', text(x(t), h - 16, f"{t:,.0f}", "tick", "middle")]
    body.append(text(x.b, h - 2, unit_name, "tick", "end"))
    for i, (name, years, words, band, mid) in enumerate(rows):
        y = 6 + row_h * (i + 0.5)
        body.append(text(left - 12, y + 4, name, "label", "end"))
        if band:
            body.append(f'<rect class="band" x="{x(band[0]):.1f}" y="{y - 8:.1f}" width="{max(2, x(band[1]) - x(band[0])):.1f}" height="16" rx="3"/>')
        for seed, year in years.items():
            if year is not None:
                body.append(f'<circle class="dot" data-seed="{seed}" cx="{x(year):.1f}" cy="{y:.1f}" r="4"/>')
                points.append((x(year), y, seed, f"World {seed}: {name[0].lower() + name[1:]}, year {year}"))
        if mid is not None:
            body.append(f'<line class="tickmark" x1="{x(mid):.1f}" x2="{x(mid):.1f}" y1="{y - 9:.1f}" y2="{y + 9:.1f}"/>')
        body.append(text(w - right + 12, y + 4, words, "value"))
    return svg(w, h, body, points, "Dots: one for each world")


def scatter(dots, x_name, y_name, w=1060, h=330):
    """{seed: (x, y)} on a scale of tens across."""
    if not dots:
        return '<p class="note">No world was measured then.</p>'
    xs, ys = [x for x, _ in dots.values()], [y for _, y in dots.values()]
    low = 10 ** math.floor(math.log10(max(min(xs), 1)))
    x = Axis(low, max(low * 10, 10 ** math.ceil(math.log10(max(*xs, 1)))), 60, w - 30, True)
    y, body, points = Axis(0, max(ys) * 1.1 or 1, h - 42, 24), [], []
    body += frame(x, y, w, h, "", x_name)
    body.append(text(x.a - 40, 12, y_name, "tick"))
    for seed, (a, b) in dots.items():
        body.append(f'<circle class="dot" data-seed="{seed}" cx="{x(a):.1f}" cy="{y(b):.1f}" r="5"/>')
        points.append((x(a), y(b), seed, f"World {seed}: {num(b)} lived in, of {num(a)} within reach"))
    return svg(w, h, body, points, f"{y_name} against {x_name}")


def spans(rows, end, w=1060, row_h=19):
    """(name, year known, year used, words): an open ring, a line and a filled dot. A row with neither says so in its words."""
    left, right = 230, 170
    x, h = Axis(0, end, left, w - right), row_h * len(rows) + 40
    body, points = [], []
    for t in x.ticks(8):
        body += [f'<line class="grid" x1="{x(t):.1f}" x2="{x(t):.1f}" y1="6" y2="{h - 32}"/>', text(x(t), h - 16, f"{t:,.0f}", "tick", "middle")]
    body.append(text(x.b, h - 2, "Year", "tick", "end"))
    for i, (name, known, used, words) in enumerate(rows):
        y = 6 + row_h * (i + 0.5)
        body += [text(left - 12, y + 4, name, "label", "end"), text(w - right + 12, y + 4, words, "value")]
        if known is not None and used is not None:
            body.append(f'<line class="span" x1="{x(known):.1f}" x2="{x(used):.1f}" y1="{y:.1f}" y2="{y:.1f}"/>')
        for year, cls, said in ((known, "ring", "known"), (used, "full", "used")):
            if year is not None:
                body.append(f'<circle class="{cls}" cx="{x(year):.1f}" cy="{y:.1f}" r="{5 if cls == "ring" else 4}"/>')
                points.append((x(year), y, None, f"{name}: {said} in half the worlds by year {year}"))
    return svg(w, h, body, points, "From known to used")


def bars(rows, unit="share", high=1.0, w=520, left=230, right=96, row_h=26, tone=""):
    """(name, value, low, high, words): a bar with a whisker."""
    x, h, body, points = Axis(0, high, left, w - right), row_h * len(rows) + 8, [], []
    for i, (name, value, lo, hi, words) in enumerate(rows):
        y = 4 + row_h * (i + 0.5)
        body.append(text(left - 10, y + 4, name, "label", "end"))
        width = x(value) - x.a
        if width > 0:
            r = min(4, width)
            body.append(f'<path class="bar {tone}" d="M{x.a} {y - 8:.1f}h{width - r:.1f}a{r:.1f} {r:.1f} 0 0 1 {r:.1f} {r:.1f}v{16 - 2 * r:.1f}a{r:.1f} {r:.1f} 0 0 1 -{r:.1f} {r:.1f}h-{width - r:.1f}z"/>')
        else:
            body.append(f'<line class="axis" x1="{x.a}" x2="{x.a}" y1="{y - 8:.1f}" y2="{y + 8:.1f}"/>')
        if lo is not None and hi > lo:
            body.append(f'<line class="whisker" x1="{x(lo):.1f}" x2="{x(hi):.1f}" y1="{y:.1f}" y2="{y:.1f}"/>')
        body.append(text(x(max(value, hi or 0)) + 7, y + 4, words, "value"))
        points.append((x(value), y, None, f"{name}: {words}" + (f"; from {num(lo, unit)} to {num(hi, unit)}" if lo is not None else "")))
    return svg(w, h, body, points, "Bars, with the range over worlds")


def stack(rows, parts, w=1060, left=120, row_h=30):
    """(name, {part: share}) as full-width bars; `parts`: [(key, name, css class)]."""
    x, h, body, points = Axis(0, 1, left, w - 20), row_h * len(rows) + 26, [], []
    for i, (name, shares) in enumerate(rows):
        y, at = 4 + row_h * i, 0.0
        body.append(text(left - 10, y + 16, name, "label", "end"))
        for key, called, cls in parts:
            share = shares.get(key, 0.0)
            if share <= 0:
                continue
            a, b = x(at), x(at + share)
            if b - a > 1:
                body.append(f'<rect class="{cls}" x="{a + 1:.1f}" y="{y}" width="{max(0.5, b - a - 2):.1f}" height="22" rx="2"/>')
            points.append(((a + b) / 2, y + 11, None, f"{name}: {called}, {num(share, 'share')}"))
            at += share
    for t in (0, 0.25, 0.5, 0.75, 1):
        body.append(text(x(t), h - 6, num(t, "share"), "tick", "middle"))
    return svg(w, h, body, points, "Shares of a whole")


def legend(parts):
    return '<div class="legend">' + "".join(f'<span><i class="{cls}"></i>{esc(name)}</span>' for _, name, cls in parts) + "</div>"

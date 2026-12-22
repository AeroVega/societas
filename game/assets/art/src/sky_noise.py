# The noise the air pass (game/assets/shaders/air.gdshader) builds its clouds, mist and dust from.
# Both pictures tile on every axis. Run it from the repository root:
#   py -3.12 game/assets/art/src/sky_noise.py
# Writes game/assets/art/sky/cloud_volume.png (96 slices of 96 x 96 in a 12 x 8 sheet: r billowing
# shapes, g fine wisps) and cloud_map.png (512 x 512: r where the cloud banks lie, g high streaks,
# b small puffs, the same shapes seen from below for shadows and reflections).
import os
import numpy as np
from PIL import Image
from itertools import product

OUT = os.path.join(os.path.dirname(__file__), "..", "sky")
rng = np.random.default_rng(20261222)


def unit(a):
    return (a - a.min()) / (a.max() - a.min())


# A blur that wraps round the edges.
def gaussian_filter(a, sigma):
    sigma = np.broadcast_to(sigma, (a.ndim,))
    f = np.fft.fftn(a)
    for axis, (n, sg) in enumerate(zip(a.shape, sigma)):
        k = np.exp(-2.0 * (np.pi * np.fft.fftfreq(n) * sg) ** 2)
        f *= k.reshape([-1 if i == axis else 1 for i in range(a.ndim)])
    return np.fft.ifftn(f).real


# 1 at a feature point falling to 0 between them: the round tops of cumulus. One point stands in
# each cell of a grid, so the nearest is always in a sample's own cell or one beside it.
def worley(shape, cells, dims):
    offset = rng.random((cells,) * dims + (dims,)).astype(np.float32)
    at = [((np.arange(n, dtype=np.float32) + 0.5) / n * cells) for n in shape]
    base = [np.floor(a).astype(int) for a in at]
    frac = np.meshgrid(*[a - b for a, b in zip(at, base)], indexing="ij", sparse=True)
    best = np.full(shape, 9.0, np.float32)
    for step in product((-1, 0, 1), repeat=dims):
        o = offset[np.ix_(*[(b + k) % cells for b, k in zip(base, step)])]
        best = np.minimum(best, sum((step[i] + o[..., i] - frac[i]) ** 2 for i in range(dims)))
    return 1.0 - np.clip(np.sqrt(best) / 1.1, 0.0, 1.0)


def smooth_noise(shape, octaves, first, gain=0.5):
    out, amp = np.zeros(shape), 1.0
    for o in range(octaves):
        s = shape[0] / (first * 2 ** o) * 0.42
        n = gaussian_filter(rng.standard_normal(shape), s)
        out += amp * n / n.std()
        amp *= gain
    return out / out.std()


V = 96
shape = (V, V, V)
billow = 0.625 * worley(shape, 4, 3) + 0.25 * worley(shape, 8, 3) + 0.125 * worley(shape, 16, 3)
perlin = unit(np.clip(smooth_noise(shape, 4, 3), -2.6, 2.6))
base = np.clip((perlin - (1.0 - billow) * 0.72) / (1.0 - (1.0 - billow) * 0.72), 0.0, 1.0)
base = unit(0.55 * base + 0.45 * billow)
wisp = unit(0.55 * worley(shape, 9, 3) + 0.3 * worley(shape, 18, 3) + 0.15 * worley(shape, 32, 3))
sheet = np.zeros((8 * V, 12 * V, 3), np.uint8)
for z in range(V):
    y, x = (z // 12) * V, (z % 12) * V
    sheet[y:y + V, x:x + V, 0] = np.round(base[z] * 255)
    sheet[y:y + V, x:x + V, 1] = np.round(wisp[z] * 255)
Image.fromarray(sheet).save(os.path.join(OUT, "cloud_volume.png"), optimize=True)

M = 512
flat = (M, M)


# Even steps of the value cover even shares of the sky, so a cover of 0.4 hides about 0.4 of it.
def ranked(a):
    r = np.empty(a.size)
    r[np.argsort(a, axis=None)] = np.linspace(0.0, 1.0, a.size)
    return r.reshape(a.shape)


banks = ranked(smooth_noise(flat, 5, 3, 0.55) + 0.9 * unit(worley(flat, 7, 2)) + 0.45 * unit(worley(flat, 17, 2)))
streak = gaussian_filter(rng.standard_normal(flat), (1.6, 26)) + 1.4 * gaussian_filter(rng.standard_normal(flat), (5, 60))
shift = np.round(9 * smooth_noise(flat, 2, 2)).astype(int)
rows = (np.arange(M)[:, None] + shift) % M
streak = ranked(gaussian_filter(streak[rows, np.arange(M)[None, :]], 0.8))
puffs = ranked(0.6 * worley(flat, 22, 2) + 0.3 * worley(flat, 44, 2) + 0.1 * worley(flat, 88, 2))
Image.fromarray(np.round(np.dstack([banks, streak, puffs]) * 255).astype(np.uint8)).save(os.path.join(OUT, "cloud_map.png"), optimize=True)

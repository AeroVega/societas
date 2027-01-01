"""Packs the square that tools/worn_land.cpp worked out into the sheet the game loads (WornLand).

python tools/worn_land_pack.py <raw file> <game/assets/terrain/worn_land.bin>

The sheet: "WORN", its side, the lowest and highest height, the heights in 16 bits, then for each place how near
a crest it is (0 the floor of a valley, 255 a crest) in 8.
"""
import struct
import sys

import numpy as np

SIDE = 2048

raw = np.fromfile(sys.argv[1], np.float32).reshape(2, SIDE, SIDE)
height, area = np.maximum(raw[0], 0) ** 0.82, raw[1]
kx, ky = np.fft.rfftfreq(SIDE)[None, :], np.fft.fftfreq(SIDE)[:, None]


def blur(a, cells):
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * cells) ** 2 * (kx ** 2 + ky ** 2)), s=a.shape)


height = blur(height, 0.7)
height = (height - height.mean()) / height.std()

# Above or below what lies round it, at three widths, each by how rough the country is there.
ridge = np.zeros_like(height)
for cells, share in ((5, 0.8), (14, 1.0), (40, 0.8)):
    above = height - blur(height, cells)
    rough = np.sqrt(blur(above * above, cells * 4)) + 0.02
    ridge += share * np.clip(above / (1.6 * rough), -1.3, 1.3)
ridge /= 2.6
# A stream's bed is the lowest there is.
cell_km = 100 / SIDE
stream = np.clip((np.log10(area / (cell_km * cell_km)) - 1.8) / 3.2, 0, 1)
stream = blur(stream, 0.8)
ridge = np.clip(ridge - 0.9 * stream * (1 - np.clip(ridge, 0, 1)), -1, 1)

low, high = float(height.min()), float(height.max())
with open(sys.argv[2], "wb") as out:
    out.write(b"WORN" + struct.pack("<Iff", SIDE, low, high))
    out.write(np.round((height - low) / (high - low) * 65535).astype("<u2").tobytes())
    out.write(np.round((ridge * 0.5 + 0.5) * 255).astype("u1").tobytes())

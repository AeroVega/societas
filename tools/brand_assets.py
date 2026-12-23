"""Makes the game's marks from the owner's two approved pictures (docs/graphics-pipeline.md).

    py -3.12 tools/brand_assets.py

Reads game/assets/branding/src/launcher-icon.png (the mark without letters) and menu-emblem.png
(the engraved emblem and the name). Writes, in game/assets/branding/: emblem.png (the title's),
icon.png and icon.ico (the window's, the exported game's and the launcher's). The pictures are
only cleaned, cropped and resized: their drawing is never changed. The small icon sizes are cut
closer and given a dark ground, so the gold still reads on a light desktop.
"""
import io
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent.parent / "game" / "assets" / "branding"


def blur(x: np.ndarray, r: int) -> np.ndarray:
    """A box blur of radius r (Pillow has none for float images)."""
    for axis in (0, 1):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (r + 1, r)
        c = np.cumsum(np.pad(x, pad, mode="edge").astype(np.float64), axis=axis)
        n = x.shape[axis]
        x = (np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis) - np.take(c, np.arange(0, n), axis)) / (2 * r + 1)
    return x


def clean(img: Image.Image) -> Image.Image:
    """Clears the faint speckle round the drawing, and carries its edge colour outward under the
    transparent pixels so that scaling never draws a dark or coloured fringe."""
    a = np.asarray(img.convert("RGBA")).astype(np.float32)
    alpha = a[..., 3]
    alpha = np.where(alpha < 20, 0.0, alpha)
    solid = alpha > 140
    rgb, weight = a[..., :3] * solid[..., None], solid.astype(np.float32)
    out = np.where(solid[..., None], a[..., :3], 0.0)
    filled = solid.copy()
    for radius in (2, 4, 8, 16, 32):
        w = blur(weight, radius)
        c = np.stack([blur(rgb[..., k], radius) for k in range(3)], -1)
        take = (~filled) & (w > 1e-3)
        out[take] = (c / np.maximum(w, 1e-6)[..., None])[take]
        filled |= take
    out[~filled] = (150, 105, 40)
    return Image.fromarray(np.dstack([out, alpha]).clip(0, 255).astype(np.uint8), "RGBA")


def crop(img: Image.Image, margin: int) -> Image.Image:
    x0, y0, x1, y1 = Image.fromarray((np.asarray(img)[..., 3] > 60).astype(np.uint8) * 255).getbbox()
    return img.crop((x0 - margin, y0 - margin, x1 + margin, y1 + margin))


def scaled(img: Image.Image, size: tuple[int, int]) -> Image.Image:
    """Resized with premultiplied colour."""
    a = np.asarray(img).astype(np.float32) / 255.0
    a[..., :3] *= a[..., 3:]
    parts = [np.asarray(Image.fromarray(a[..., k]).resize(size, Image.LANCZOS)) for k in range(4)]
    alpha = np.clip(parts[3], 0, 1)
    rgb = [np.where(alpha > 1e-3, p / np.maximum(alpha, 1e-3), 0) for p in parts[:3]]
    return Image.fromarray((np.dstack(rgb + [alpha]).clip(0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")


def icon(mark: Image.Image, size: int) -> Image.Image:
    """The mark on a round-cornered charcoal tile. The smaller the size, the nearer the edges."""
    k = 4 if size < 128 else 2
    big = size * k
    tile = Image.new("L", (big, big), 0)
    ImageDraw.Draw(tile).rounded_rectangle((0, 0, big - 1, big - 1), radius=int(big * 0.18), fill=255)
    y, x = np.mgrid[0:big, 0:big] / big
    glow = np.exp(-(((x - 0.62) ** 2 + (y - 0.42) ** 2) / 0.16))[..., None]
    ground = np.array([17, 13, 11]) + glow * np.array([30, 17, 7])
    out = Image.fromarray(np.dstack([ground, np.asarray(tile)]).astype(np.uint8), "RGBA")
    inset = 0.02 if size <= 24 else 0.05 if size <= 48 else 0.085
    w = int(big * (1 - 2 * inset))
    h = round(w * mark.height / mark.width)
    m = scaled(mark, (w, h))
    if size <= 32:  # the thin arcs keep their weight when a pixel is wider than they are
        a = m.split()[3].filter(ImageFilter.MaxFilter(3))
        rgb = Image.new("RGB", m.size, (246, 190, 84))
        rgb.paste(m.convert("RGB"), mask=m.split()[3])
        m = Image.merge("RGBA", (*rgb.split(), a))
    out.alpha_composite(m, (int(big * inset), (big - h) // 2))
    return scaled(out, (size, size))


def write_ico(path: Path, images: list[Image.Image]) -> None:
    """An .ico with one entry a size: PNG at 256, plain bitmaps below (older shells need them)."""
    entries, blobs, offset = [], [], 6 + 16 * len(images)
    for im in images:
        n = im.width
        if n >= 256:
            buf = io.BytesIO()
            im.save(buf, "PNG")
            data = buf.getvalue()
        else:
            bgra = np.asarray(im)[::-1, :, [2, 1, 0, 3]].tobytes()
            data = struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, len(bgra), 0, 0, 0, 0) + bgra + bytes((n + 31) // 32 * 4 * n)
        entries.append(struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), offset))
        blobs.append(data)
        offset += len(data)
    path.write_bytes(struct.pack("<HHH", 0, 1, len(images)) + b"".join(entries) + b"".join(blobs))


def main() -> None:
    emblem = crop(clean(Image.open(HERE / "src" / "menu-emblem.png")), 14)
    emblem.save(HERE / "emblem.png", optimize=True)
    mark = crop(clean(Image.open(HERE / "src" / "launcher-icon.png")), 4)
    icon(mark, 256).save(HERE / "icon.png", optimize=True)
    write_ico(HERE / "icon.ico", [icon(mark, n) for n in (256, 128, 64, 48, 40, 32, 24, 20, 16)])
    print("emblem", emblem.size, "mark", mark.size)


if __name__ == "__main__":
    main()

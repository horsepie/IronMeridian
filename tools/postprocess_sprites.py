"""Downsample, outline, palette-snap and contact-sheet Iron Meridian sprites.

Usage:
  python3 tools/postprocess_sprites.py --raw /tmp/mech_v12/raw \
      --out /tmp/mech_v12 --variant player --size 64 --palette player
"""

import argparse
import json
import os
from collections import deque

from PIL import Image, ImageDraw

import palettes as palette_mod

BAYER4 = [
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
]


def downsample(path, size):
    im = Image.open(path).convert("RGBA")
    return im.resize((size, size), Image.BOX)


def threshold_alpha(im):
    out = im.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, a = px[x, y]
            px[x, y] = (r, g, b, 255) if a >= 128 else (0, 0, 0, 0)
    return out


def nearest_palette(rgb, palette):
    best = palette[0]
    best_d = 1 << 30
    for p in palette:
        d = ((rgb[0] - p[0]) ** 2 + (rgb[1] - p[1]) ** 2
             + (rgb[2] - p[2]) ** 2)
        if d < best_d:
            best_d = d
            best = p
    return best


def quantize(im, palette, dither=10.0):
    out = im.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            if dither > 0:
                n = (BAYER4[y % 4][x % 4] / 16.0 - 0.5) * dither
                r = max(0, min(255, int(round(r + n))))
                g = max(0, min(255, int(round(g + n))))
                b = max(0, min(255, int(round(b + n))))
            pr, pg, pb = nearest_palette((r, g, b), palette)
            px[x, y] = (pr, pg, pb, 255)
    return out


def add_outline(im, color=(18, 16, 15)):
    out = im.copy()
    px = out.load()
    w, h = out.size
    edge = []
    for y in range(h):
        for x in range(w):
            if px[x, y][3] != 0:
                continue
            filled = False
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx == 0 and dy == 0:
                        continue
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h and px[nx, ny][3] != 0:
                        filled = True
                        break
                if filled:
                    break
            if filled:
                edge.append((x, y))
    for x, y in edge:
        px[x, y] = (*color, 255)
    return out


def alpha_mask(im):
    return [[im.getpixel((x, y))[3] != 0 for x in range(im.width)]
            for y in range(im.height)]


def components(im):
    mask = alpha_mask(im)
    h, w = im.height, im.width
    seen = [[False] * w for _ in range(h)]
    sizes = []
    for y in range(h):
        for x in range(w):
            if not mask[y][x] or seen[y][x]:
                continue
            q = deque([(x, y)])
            seen[y][x] = True
            n = 0
            while q:
                cx, cy = q.popleft()
                n += 1
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = cx + dx, cy + dy
                    if 0 <= nx < w and 0 <= ny < h and mask[ny][nx] \
                            and not seen[ny][nx]:
                        seen[ny][nx] = True
                        q.append((nx, ny))
            sizes.append(n)
    sizes.sort(reverse=True)
    return sizes


def iou(im1, im2):
    m1 = alpha_mask(im1)
    m2 = alpha_mask(im2)
    inter = 0
    union = 0
    for y in range(im1.height):
        for x in range(im1.width):
            a, b = m1[y][x], m2[y][x]
            if a and b:
                inter += 1
            if a or b:
                union += 1
    return inter / union if union else 0.0


def stats(im, colors):
    a = im.split()[3]
    bbox = a.getbbox()
    opaque = sum(1 for v in a.getdata() if v > 0)
    comps = components(im)
    used = len(set(im.getdata()))
    return {
        "bbox": list(bbox) if bbox else None,
        "coverage_pct": round(100.0 * opaque / (im.width * im.height), 2),
        "colours": used,
        "palette_size": len(colors),
        "components": len(comps),
        "largest_component_pct": round(
            100.0 * comps[0] / opaque, 2) if comps and opaque else 0.0,
        "margins": {
            "left": bbox[0] if bbox else None,
            "top": bbox[1] if bbox else None,
            "right": im.width - bbox[2] if bbox else None,
            "bottom": im.height - bbox[3] if bbox else None,
        } if bbox else None,
    }


def checker(size, a=(38, 42, 52), b=(30, 34, 42), cell=8):
    im = Image.new("RGBA", size, (*a, 255))
    d = ImageDraw.Draw(im)
    for y in range(0, size[1], cell):
        for x in range(0, size[0], cell):
            if ((x // cell) + (y // cell)) % 2 == 0:
                d.rectangle((x, y, x + cell - 1, y + cell - 1), fill=(*b, 255))
    return im


def contact_sheet(images, out_path, labels, upscale=4):
    cell = images[0].width * upscale
    pad = 10
    label_h = 16
    cols, rows = 4, 2
    width = cols * (cell + pad) + pad
    height = rows * (cell + pad + label_h) + pad
    sheet = checker((width, height))
    draw = ImageDraw.Draw(sheet)
    for i, (im, label) in enumerate(zip(images, labels)):
        r, c = divmod(i, cols)
        x = pad + c * (cell + pad)
        y = pad + r * (cell + pad + label_h) + label_h
        draw.text((x, y - label_h + 2), label, fill=(210, 216, 228, 255))
        if upscale != 1:
            im = im.resize((cell, cell), Image.NEAREST)
        sheet.alpha_composite(im, (x, y))
    sheet.save(out_path)
    return out_path


def silhouette_sheet(images, out_path, labels, upscale=4):
    cell = images[0].width * upscale
    pad = 10
    width = 4 * (cell + pad) + pad
    height = 2 * (cell + pad) + pad
    sheet = Image.new("RGBA", (width, height), (18, 20, 26, 255))
    for i, im in enumerate(images):
        r, c = divmod(i, 4)
        x = pad + c * (cell + pad)
        y = pad + r * (cell + pad)
        sil = Image.new("RGBA", im.size, (0, 0, 0, 0))
        px = sil.load()
        for yy in range(im.height):
            for xx in range(im.width):
                if im.getpixel((xx, yy))[3] != 0:
                    px[xx, yy] = (225, 230, 240, 255)
        sil = sil.resize((cell, cell), Image.NEAREST)
        sheet.alpha_composite(sil, (x, y))
    sheet.save(out_path)
    return out_path


def game_context(images, out_path, scale=1):
    w, h = 640, 200
    im = Image.new("RGBA", (w, h), (16, 20, 28, 255))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 150, w, h), fill=(58, 60, 70, 255))
    for bx in (60, 210, 430, 560):
        d.rectangle((bx, 118, bx + 48, 150), fill=(72, 72, 82, 255))
    for bx in (150, 330, 500):
        d.rectangle((bx, 134, bx + 40, 150), fill=(120, 170, 100, 255))
    gap = 8
    total = len(images) * 64 * scale + (len(images) - 1) * gap
    x = (w - total) // 2
    for sprite in images:
        if scale != 1:
            sprite = sprite.resize((64 * scale, 64 * scale), Image.NEAREST)
        im.alpha_composite(sprite, (x, 150 - sprite.height))
        x += sprite.width + gap
    im.save(out_path)
    return out_path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--raw", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--variant", default="player")
    ap.add_argument("--size", type=int, default=64)
    ap.add_argument("--palette", default="player")
    ap.add_argument("--dither", type=float, default=3.0)
    ap.add_argument("--dirs", type=int, default=8)
    ns = ap.parse_args()

    os.makedirs(ns.out, exist_ok=True)
    hexes = palette_mod.PALETTES[ns.palette]
    palette = [palette_mod.hex_to_rgb(h) for h in hexes]
    outline_color = palette_mod.hex_to_rgb(hexes[0])

    finals = []
    raws = []
    for i in range(ns.dirs):
        raw_path = os.path.join(ns.raw, f"{ns.variant}_dir{i}.png")
        raw = Image.open(raw_path).convert("RGBA")
        raws.append(raw)
        im = downsample(raw_path, ns.size)
        im = threshold_alpha(im)
        im = quantize(im, palette, dither=ns.dither)
        im = add_outline(im, outline_color)
        im.save(os.path.join(ns.out, f"{ns.variant}_dir{i}.png"))
        finals.append(im)
        print(f"POST {i}: {stats(im, hexes)}")

    labels = [f"dir{i}  {i * 45}deg" for i in range(ns.dirs)]
    contact_sheet(finals, os.path.join(ns.out, "contact.png"), labels, 4)
    contact_sheet(raws, os.path.join(ns.out, "contact_raw.png"), labels, 1)
    silhouette_sheet(finals, os.path.join(ns.out, "silhouette.png"), labels, 4)
    game_context(finals, os.path.join(ns.out, "game_context.png"), 1)

    per_frame = {f"dir{i}": stats(finals[i], hexes) for i in range(ns.dirs)}
    pairs = {}
    for i in range(ns.dirs):
        for j in range(i + 1, ns.dirs):
            pairs[f"{i}-{j}"] = round(iou(finals[i], finals[j]), 3)
    report = {
        "variant": ns.variant,
        "palette": ns.palette,
        "dither": ns.dither,
        "frames": per_frame,
        "iou": pairs,
        "dir0_vs_dir4": pairs.get("0-4"),
    }
    with open(os.path.join(ns.out, "stats.json"), "w") as f:
        json.dump(report, f, indent=2)
    print(f"CONTACT {os.path.join(ns.out, 'contact.png')}")
    print(f"CONTACT_RAW {os.path.join(ns.out, 'contact_raw.png')}")
    print(f"SILHOUETTE {os.path.join(ns.out, 'silhouette.png')}")
    print(f"GAME_CONTEXT {os.path.join(ns.out, 'game_context.png')}")
    print(f"STATS {os.path.join(ns.out, 'stats.json')}")


if __name__ == "__main__":
    main()

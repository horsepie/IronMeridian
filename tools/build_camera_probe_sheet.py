"""Postprocess camera-probe raws and assemble labelled review sheets.

Reads <probe>/probe.json written by tools/camera_probe.py, applies the normal
sprite postprocess to every frame, then writes:
  <probe>/camera_probe_sheet.png  focus: directions 1, 2, 6, 7 at 4x
  <probe>/camera_probe_all.png    all 8 directions at 2x
  <probe>/probe_stats.json        per-frame stats and selected IoUs

Usage:
  python3 tools/build_camera_probe_sheet.py --probe /tmp/mech_camera_probe
"""

import argparse
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import palettes as palette_mod  # noqa: E402
from postprocess_sprites import (  # noqa: E402
    add_outline, checker, downsample, iou, quantize, stats, threshold_alpha,
)

FOCUS_DIRS = [1, 2, 6, 7]
FONT_CANDIDATES = (
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
)


def font(size):
    for path in FONT_CANDIDATES:
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def variant_biases(variant, dirs):
    value = variant["azimuth_bias"]
    if isinstance(value, (int, float)):
        return [float(value)] * dirs
    return [float(v) for v in value]


def process_variant(root, variant, dirs, size, palette, outline, dither):
    """Downsample/quantize one variant's raws and save processed dir frames."""
    vdir = os.path.join(root, variant["name"])
    frames = []
    for i in range(dirs):
        raw_path = os.path.join(vdir, "raw", f"player_dir{i}.png")
        im = downsample(raw_path, size)
        im = threshold_alpha(im)
        im = quantize(im, palette, dither=dither)
        im = add_outline(im, outline)
        im.save(os.path.join(vdir, f"player_dir{i}.png"))
        frames.append(im)
    return frames


def draw_cell(sheet, draw, im, x, y, cell, label, label_font):
    thumb = im.resize((cell, cell), Image.NEAREST)
    backdrop = checker((cell, cell), cell=8)
    backdrop.alpha_composite(thumb)
    sheet.alpha_composite(backdrop, (x, y))
    draw.rectangle((x, y, x + cell - 1, y + cell - 1),
                   outline=(58, 64, 74, 255), width=1)
    draw.text((x + 2, y + cell + 2), label, font=label_font,
              fill=(188, 196, 210, 255))


def build_sheet(root, variants, frames_by_variant, columns, path, size, scale,
                title):
    cell = size * scale
    pad = 18
    label_w = 220
    gap = 12
    title_h = 34
    header_h = 30
    caption_h = 20
    row_gap = 8
    content_x = pad + label_w
    width = content_x + len(columns) * cell + (len(columns) - 1) * gap + pad
    row_h = cell + caption_h
    height = (pad + title_h + header_h + len(variants) * row_h
              + (len(variants) - 1) * row_gap + pad)

    sheet = Image.new("RGBA", (width, height), (24, 27, 34, 255))
    draw = ImageDraw.Draw(sheet)
    draw.text((pad, pad), title, font=font(20), fill=(232, 234, 240, 255))

    for c, direction in enumerate(columns):
        x = content_x + c * (cell + gap)
        draw.text((x + 2, pad + title_h + 4), f"dir{direction}",
                  font=font(15), fill=(212, 218, 230, 255))

    for r, variant in enumerate(variants):
        y = pad + title_h + header_h + r * (row_h + row_gap)
        draw.text((pad, y + 4), variant["label"], font=font(14),
                  fill=(232, 234, 240, 255))
        biases = variant_biases(variant, 8)
        for c, direction in enumerate(columns):
            x = content_x + c * (cell + gap)
            actual = (direction * 45.0 + biases[direction]) % 360.0
            draw_cell(sheet, draw, frames_by_variant[variant["name"]][direction],
                      x, y, cell, f"{actual:.0f} deg", font(13))

    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    sheet.save(path)
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--probe", default="/tmp/mech_camera_probe")
    ap.add_argument("--size", type=int, default=64)
    ap.add_argument("--palette", default="player")
    ap.add_argument("--dither", type=float, default=3.0)
    ap.add_argument("--scale", type=int, default=4)
    ns = ap.parse_args()

    root = os.path.abspath(ns.probe)
    with open(os.path.join(root, "probe.json")) as fh:
        manifest = json.load(fh)

    hexes = palette_mod.get_palette(ns.palette)
    palette = [palette_mod.hex_to_rgb(h) for h in hexes]
    outline = palette_mod.hex_to_rgb(hexes[0])
    dirs = manifest["dirs"]
    variants = manifest["variants"]

    frames_by_variant = {}
    report = {"variants": {}}
    for variant in variants:
        frames = process_variant(root, variant, dirs, ns.size, palette,
                                 outline, ns.dither)
        frames_by_variant[variant["name"]] = frames
        per_frame = {f"dir{i}": stats(frames[i], hexes) for i in range(dirs)}
        pairs = {}
        for i, j in ((0, 1), (7, 0), (0, 4), (1, 2), (5, 6)):
            pairs[f"{i}-{j}"] = round(iou(frames[i], frames[j]), 3)
        report["variants"][variant["name"]] = {
            "label": variant["label"],
            "elevation": variant["elevation"],
            "azimuth_bias": variant["azimuth_bias"],
            "frames": per_frame,
            "iou": pairs,
        }
        print(f"PROCESSED {variant['label']}: "
              f"adjacent 0-1 {pairs['0-1']:.2f}, 7-0 {pairs['7-0']:.2f}")

    focus_path = os.path.join(root, "camera_probe_sheet.png")
    build_sheet(
        root, variants, frames_by_variant, FOCUS_DIRS, focus_path, ns.size,
        ns.scale,
        "Mk II camera probe - dirs 1/2/6/7 - final look, head band, no rifle",
    )
    all_path = os.path.join(root, "camera_probe_all.png")
    build_sheet(
        root, variants, frames_by_variant, list(range(dirs)), all_path,
        ns.size, 2,
        "Mk II camera probe - all directions - final look, head band, no rifle",
    )

    stats_path = os.path.join(root, "probe_stats.json")
    with open(stats_path, "w") as fh:
        json.dump(report, fh, indent=2)

    print(f"SHEET {focus_path}")
    print(f"SHEET_ALL {all_path}")
    print(f"STATS {stats_path}")


if __name__ == "__main__":
    main()

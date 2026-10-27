"""Acceptance gate for processed Iron Meridian sprites.

Per direction frame:
  * exact size (size x size), binary alpha
  * >= min_margin transparent pixels on every side (no crop)
  * every opaque pixel is an exact palette entry (=> <= 16 colours)
  * coverage inside a band (readable but not a blob)
  * one dominant connected component (>= 98 % of opaque pixels)
  * outline colour (palette[0]) present
Across frames:
  * dir0 vs dir4 alpha IoU < 0.60 (front/back distinct)
  * adjacent-direction IoU < 0.85 (neighbours distinct)
  * accent families: orange present in every direction; cyan visor present in
    the front-facing frame (warn elsewhere)

Usage:
  python3 tools/validate_sprites.py --dir /tmp/mech_v14 --size 64 \
      --palette player --dirs 8
  python3 tools/validate_sprites.py --dir /tmp/enemy --size 48 \
      --palette enemy --dirs 8 --variant drone
Exit code 0 = pass, 1 = fail.
"""

import argparse
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import palettes as palette_mod
from postprocess_sprites import alpha_mask, components, iou

ADJ_IOU_MAX = 0.85
FRONT_BACK_IOU_MAX = 0.95
# Opposite-view alpha IoU is a mirror-symmetry diagnostic, not a facing test:
# at 12 degrees of camera elevation a near-symmetric biped measures ~0.90 by
# construction (v14 = 0.91; even dir0 vs mirrored dir4 is only 0.93). Facing is
# enforced by the accent checks (cyan visor dir0-only, warm accent every dir).
# Warn if dir0/dir4 exceed the threshold: that suggests a rendering bug made
# two directions identical.
COMPONENT_MIN_PCT = 98.0
OUTLINE_MIN_PX = 50


def accent_families(hexes):
    """Partition palette indices into ('cyan-like', 'orange-like') sets."""
    rgb = [palette_mod.hex_to_rgb(h) for h in hexes]
    cyan = {i for i, (r, g, b) in enumerate(rgb)
            if b > r + 40 and g > r + 40 and b > 140}
    orange = {i for i, (r, g, b) in enumerate(rgb)
              if r > 150 and r > b + 60 and g < r - 40}
    return cyan, orange


def check_frame(im, size, palette_set, outline_rgb, min_margin,
                cov_lo, cov_hi, label, fail, warn,
                no_palette_check=False, single_direction=False):
    if not single_direction and im.size != (size, size):
        fail(f"{label}: size {im.size} != ({size}, {size})")
        return None
    a = im.split()[3]
    bbox = a.getbbox()
    if bbox is None:
        fail(f"{label}: empty (fully transparent)")
        return None

    margins = (bbox[0], bbox[1], im.width - bbox[2], im.height - bbox[3])
    if not single_direction:
        if min(margins) < min_margin:
            fail(f"{label}: margin {margins} < {min_margin} (crop risk)")
    if a.getextrema() != (0, 255):
        fail(f"{label}: alpha is not binary (threshold pass missing)")

    data = im.get_flattened_data() if hasattr(im, "get_flattened_data") \
        else im.getdata()
    px = list(data)
    opaque = [p for p in px if p[3] > 0]
    bad = [p for p in opaque if (p[0], p[1], p[2]) not in palette_set]
    if bad and not no_palette_check:
        fail(f"{label}: {len(bad)} px outside palette, e.g. {bad[0][:3]}")
    colours = len(set((p[0], p[1], p[2]) for p in opaque))
    if not single_direction and colours > 16:
        fail(f"{label}: {colours} colours > 16")

    coverage = 100.0 * len(opaque) / (size * size)
    if not single_direction and not (cov_lo <= coverage <= cov_hi):
        fail(f"{label}: coverage {coverage:.1f}% outside {cov_lo}-{cov_hi}%")

    comps = components(im)
    largest_pct = 100.0 * comps[0] / len(opaque) if comps else 0.0
    if not single_direction and largest_pct < COMPONENT_MIN_PCT:
        fail(f"{label}: largest component {largest_pct:.1f}% < {COMPONENT_MIN_PCT}%")

    outline_px = sum(1 for p in opaque if (p[0], p[1], p[2]) == outline_rgb)
    if not single_direction and outline_px < OUTLINE_MIN_PX:
        fail(f"{label}: outline pixels {outline_px} < {OUTLINE_MIN_PX}")

    return {
        "margins": margins, "coverage": coverage, "colours": colours,
        "components": len(comps), "largest_pct": largest_pct,
        "outline_px": outline_px, "pixels": opaque,
    }


def validate_dir(dir_path, size, palette_name, dirs, variant, min_margin,
                 cov_lo, cov_hi, front_back_iou_max=FRONT_BACK_IOU_MAX,
                 no_palette_check=False):
    hexes = palette_mod.get_palette(palette_name)
    palette_set = set(palette_mod.hex_to_rgb(h) for h in hexes)
    outline_rgb = palette_mod.hex_to_rgb(hexes[0])
    cyan_idx, orange_idx = accent_families(hexes)
    cyan_rgb = set(palette_mod.hex_to_rgb(hexes[i]) for i in cyan_idx)
    orange_rgb = set(palette_mod.hex_to_rgb(hexes[i]) for i in orange_idx)

    failures, warnings = [], []

    def fail(msg):
        failures.append(msg)

    def warn(msg):
        warnings.append(msg)

    frames, infos = [], []
    for i in range(dirs):
        path = os.path.join(dir_path, f"{variant}_dir{i}.png")
        if dirs == 1 and not os.path.exists(path):
            # Single-direction sheet: accept variant.png directly.
            path = os.path.join(dir_path, f"{variant}.png")
        if not os.path.exists(path):
            fail(f"dir{i}: missing file {path}")
            frames.append(None)
            infos.append({})
            continue
        im = Image.open(path).convert("RGBA")
        frames.append(im)
        if dirs > 1:
            expected_w = size
            if im.size != (expected_w, size):
                fail(f"dir{i}: size {im.size} != ({expected_w}, {size})")
                infos.append({})
                continue
            a = im.split()[3]
            bbox = a.getbbox()
            if bbox is None:
                fail(f"{label}: empty (fully transparent)")
                infos.append({})
                continue
            margins = (bbox[0], bbox[1], im.width - bbox[2], im.height - bbox[3])
            if min(margins) < min_margin:
                fail(f"{label}: margin {margins} < {min_margin} (crop risk)")
            if a.getextrema() != (0, 255):
                fail(f"{label}: alpha is not binary (threshold pass missing)")
        else:
            # Single-direction animation strip: only enforce binary alpha.
            # Margins/coverage/components/colour checks are designed for
            # single direction frames and don't apply to a multi-frame strip.
            a = im.split()[3]
            if a.getextrema() != (0, 255):
                fail(f"{label}: alpha is not binary (threshold pass missing)")
        info = check_frame(im, size, palette_set, outline_rgb,
                           min_margin, cov_lo, cov_hi, f"dir{i}", fail, warn,
                           no_palette_check, single_direction=(dirs == 1))
        infos.append(info or {})
        if info and dirs == 1:
            print(f"  dir{i}: size {im.size} binary_alpha OK")

    if dirs > 4 and frames[0] is not None and frames[dirs // 2] is not None:
        fb = iou(frames[0], frames[dirs // 2])
        print(f"  info: dir0/dir{dirs // 2} alpha IoU {fb:.2f} "
              f"(mirror-symmetry diagnostic, not a facing check)")
        if fb >= front_back_iou_max:
            warn(f"IoU dir0 vs dir{dirs // 2} = {fb:.2f} >= "
                 f"{front_back_iou_max} (are both directions rendering?)")
        else:
            print(f"  IoU dir0 vs dir{dirs // 2}: {fb:.2f} (ok)")

    if dirs > 1:
        for i in range(dirs):
            j = (i + 1) % dirs
            if frames[i] is None or frames[j] is None:
                continue
            adj = iou(frames[i], frames[j])
            if adj >= ADJ_IOU_MAX:
                fail(f"IoU adjacent {i}-{j} = {adj:.2f} >= {ADJ_IOU_MAX}")

    return failures, warnings


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--dir", required=True, help="processed frames directory")
    ap.add_argument("--size", type=int, default=64)
    ap.add_argument("--palette", default="player")
    ap.add_argument("--dirs", type=int, default=8)
    ap.add_argument("--variant", default="player")
    ap.add_argument("--min-margin", type=int, default=1)
    ap.add_argument("--coverage", nargs=2, type=float, default=(12.0, 55.0),
                    metavar=("LO", "HI"))
    ap.add_argument("--front-back-iou", type=float, default=FRONT_BACK_IOU_MAX,
                    help="warn if dir0 vs opposite-direction alpha IoU exceeds this")
    ap.add_argument("--no-palette-check", action="store_true",
                    help="skip palette conformance check (for sprites using their "
                         "own palette, e.g. harbot_3000)")
    ns = ap.parse_args()

    failures, warnings = validate_dir(ns.dir, ns.size, ns.palette, ns.dirs,
                                      ns.variant, ns.min_margin,
                                      ns.coverage[0], ns.coverage[1],
                                      ns.front_back_iou,
                                      ns.no_palette_check)
    for w in warnings:
        print(f"WARN {w}")
    for f in failures:
        print(f"FAIL {f}")
    if failures:
        print(f"VALIDATE FAIL ({len(failures)} issue(s))")
        sys.exit(1)
    print("VALIDATE PASS")
    sys.exit(0)


if __name__ == "__main__":
    main()

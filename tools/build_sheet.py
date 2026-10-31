"""Assemble game-ready sprite sheets from processed direction frames.

Layout: rows = directions (dir0 front at the top row), columns = animation
frames within that direction. A single-frame sheet is 8 rows x 1 column.

Input naming (produced by postprocess_sprites.py / future animation renders):
  single frame:  {variant}_dir{i}.png
  animation:     {variant}_dir{i}_f{k}.png   (use --frame-count > 1)

Output: one PNG plus a JSON sidecar ({out}.json) describing the layout so
game code does not hardcode cell rectangles:

  {"variant", "cell_w", "cell_h", "dirs", "frames", "rows", "cols",
   "row_for_dir": {"0": 0, ...}, "col_for_frame": {"0": 0, ...}}

Usage:
  # Full 8-direction (turning) sheet - static dirs, one cell each:
  python3 tools/build_sheet.py --frames /tmp/mech_v14 --out /tmp/mech_v14/sheet_player.png \
      --size 64 --dirs 8 --variant player
  # Animated 8-direction sheet (all dirs animated):
  python3 tools/build_sheet.py --frames /tmp/mech_walk/processed \
      --out /tmp/sheet_walk.png --frame-count 8 --variant player
  # Side-on sheet (dirs 2/6 only) - focus for side-scrolling:
  python3 tools/build_sheet.py --frames /tmp/mech_walk/processed \
      --out /tmp/sheet_walk_side.png --size 64 --variant player \
      --frame-count 8 --side-only
"""

import argparse
import json
import os
import sys

from PIL import Image


# Side-scroller focus: dirs 2 (right-facing) and 6 (left-facing) are the
# side-on views. All other dirs are treated as turning frames and are handled
# by a separate sheet command.
SIDE_DIRS = [2, 6]


def frame_path(frames_dir, variant, direction, frame, frame_count):
    if frame_count == 1:
        return os.path.join(frames_dir, f"{variant}_dir{direction}.png")
    path = os.path.join(frames_dir, f"{variant}_dir{direction}_f{frame}.png")
    if not os.path.exists(path):
        # Non-animated dir: fall back to the static frame 0.
        path = os.path.join(frames_dir, f"{variant}_dir{direction}.png")
    return path


def build_sheet(frames_dir, out_path, size, dirs, variant, frame_count,
                side_only=False):
    if side_only:
        ordered_dirs = list(SIDE_DIRS)
    else:
        ordered_dirs = list(range(dirs))
    sheet = Image.new("RGBA", (size * frame_count, size * len(ordered_dirs)),
                      (0, 0, 0, 0))
    missing = []
    row_for_dir = {}
    for row_idx, d in enumerate(ordered_dirs):
        row_for_dir[str(d)] = row_idx
        for f in range(frame_count):
            path = frame_path(frames_dir, variant, d, f, frame_count)
            if not os.path.exists(path):
                missing.append(path)
                continue
            cell = Image.open(path).convert("RGBA")
            if cell.size != (size, size):
                raise SystemExit(
                    f"{path}: size {cell.size} != ({size}, {size})")
            sheet.alpha_composite(cell, (f * size, row_idx * size))
    if missing:
        raise SystemExit(f"missing {len(missing)} frame(s), e.g. {missing[0]}")

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    sheet.save(out_path)
    meta = {
        "variant": variant,
        "cell_w": size,
        "cell_h": size,
        "dirs": len(ordered_dirs),
        "frames": frame_count,
        "rows": len(ordered_dirs),
        "cols": frame_count,
        "row_for_dir": row_for_dir,
        "col_for_frame": {str(f): f for f in range(frame_count)},
    }
    with open(out_path + ".json", "w") as fh:
        json.dump(meta, fh, indent=2)
    return out_path, meta


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--frames", required=True,
                    help="directory with processed {variant}_dir{i}[_f{k}].png")
    ap.add_argument("--out", required=True, help="output sheet PNG path")
    ap.add_argument("--size", type=int, default=64, help="cell size in px")
    ap.add_argument("--dirs", type=int, default=8)
    ap.add_argument("--variant", default="player")
    ap.add_argument("--frame-count", type=int, default=1)
    ap.add_argument("--side-only", action="store_true",
                    help="emit only side-on dirs (2/6) rows instead of all "
                         "directions; side-scroller focused sheet")
    ns = ap.parse_args()

    path, meta = build_sheet(ns.frames, ns.out, ns.size, ns.dirs, ns.variant,
                             ns.frame_count, side_only=ns.side_only)
    print(f"SHEET {path} ({meta['cols']}x{meta['rows']} cells of "
          f"{meta['cell_w']}px)")
    print(f"LAYOUT {path}.json")


if __name__ == "__main__":
    main()

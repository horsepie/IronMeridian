"""Assemble animated GIF previews from processed side-on sprite frames.

Pure-Pillow (no Blender required). Outputs an animated GIF from the rendered
side-on frames (dirs 2/6) so walk/idle/attack cycles can be reviewed in motion.

Usage:
  # Walk cycle, both left/right sides, 100ms/frame, 2x nearest-neighbour, loop:
  python3 tools/make_gif.py --frames /tmp/mech_side_walk \
      --out /tmp/mech_side_walk/walk.gif --cycle walk --dir both \
      --duration 100 --loop 0 --scale 2
  # Right side only:
  python3 tools/make_gif.py --frames /tmp/mech_side_walk \
      --out /tmp/mech_side_walk/walk_right.gif --dir 2 --duration 100

Input naming (produced by postprocess_sprites.py):
  {variant}_dir{d}_f{k}.png   (animated dirs)
  {variant}_dir{d}.png         (static fallback)

Output:
  {out} or {stem}_dir{d}.gif when --dir both
"""

import argparse
import glob
import os
import re
import sys

from PIL import Image


SIDE_DIRS = [2, 6]


def detect_frame_count(frames_dir, variant, direction):
    """Auto-detect the number of animation frames for a direction.

    Returns the count of {variant}_dir{direction}_f{k}.png files, or 1 if only
    the static {variant}_dir{direction}.png exists.
    """
    pattern = os.path.join(frames_dir, f"{variant}_dir{direction}_f*.png")
    frames = glob.glob(pattern)
    if not frames:
        static = os.path.join(frames_dir, f"{variant}_dir{direction}.png")
        return 1 if os.path.exists(static) else 0
    nums = []
    for p in frames:
        m = re.search(r"_f(\d+)\.png$", p)
        if m:
            nums.append(int(m.group(1)))
    return max(nums) + 1 if nums else 0


def load_frames(frames_dir, variant, direction, frame_count, scale):
    """Load and upscale all frames for one direction."""
    ims = []
    for k in range(frame_count):
        path = os.path.join(frames_dir, f"{variant}_dir{direction}_f{k}.png")
        if not os.path.exists(path):
            path = os.path.join(frames_dir, f"{variant}_dir{direction}.png")
        im = Image.open(path).convert("RGBA")
        if scale != 1:
            im = im.resize((im.width * scale, im.height * scale),
                           Image.NEAREST)
        ims.append(im)
    return ims


def save_gif(frames, out_path, duration, loop):
    """Save an animated GIF with infinite loop and restore-to-background disposal."""
    if not frames:
        raise SystemExit(f"no frames to write GIF: {out_path}")
    out_dir = os.path.dirname(os.path.abspath(out_path))
    if out_dir:
        os.makedirs(out_dir, exist_ok=True)
    frames[0].save(
        out_path,
        save_all=True,
        append_images=frames[1:],
        duration=duration,
        loop=loop,
        disposal=2,
        transparency=0,
    )


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--frames", required=True,
                    help="directory with processed {variant}_dir{i}_f{k}.png")
    ap.add_argument("--out", required=True, help="output GIF path")
    ap.add_argument("--variant", default="player")
    ap.add_argument("--cycle", default="walk",
                    choices=["idle", "walk", "attack"],
                    help="animation cycle name (for frame count defaults)")
    ap.add_argument("--dir", default="both", choices=["2", "6", "both"],
                    help="side to animate: 2=right, 6=left, both=both "
                         "(default both -> writes {stem}_dir2.gif + dir6.gif)")
    ap.add_argument("--duration", type=int, default=100,
                    help="per-frame duration in ms (default 100 = 10 FPS)")
    ap.add_argument("--loop", type=int, default=0,
                    help="GIF loop count; 0 = infinite (default)")
    ap.add_argument("--scale", type=int, default=2,
                    help="nearest-neighbour upscale factor (default 2)")
    ap.add_argument("--frame-count", type=int, default=None,
                    help="override auto-detected frames per direction")
    ns = ap.parse_args()

    dirs = SIDE_DIRS if ns.dir == "both" else [int(ns.dir)]

    default_counts = {"idle": 4, "walk": 8, "attack": 4}

    out_path = ns.out
    stem, ext = os.path.splitext(out_path)
    if ext.lower() not in (".gif", ""):
        out_path = stem + ".gif"

    for d in dirs:
        count = ns.frame_count if ns.frame_count is not None else \
            detect_frame_count(ns.frames, ns.variant, d)
        if count == 0:
            print(f"SKIP dir {d}: no frames found for {ns.variant}")
            continue
        frames = load_frames(ns.frames, ns.variant, d, count, ns.scale)
        if ns.dir == "both":
            single_out = f"{stem}_dir{d}.gif"
        else:
            single_out = out_path
        save_gif(frames, single_out, ns.duration, ns.loop)
        print(f"GIF {single_out} ({count} frames x {ns.duration}ms, "
              f"loop={ns.loop}, scale={ns.scale}x)")


if __name__ == "__main__":
    main()

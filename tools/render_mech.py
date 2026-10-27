"""Render an Iron Meridian mech turntable deterministically.

Blender CLI:
  blender -b --python tools/render_mech.py -- --look blockout \
      --out /tmp/mech_v12 --size 64 --ss 4 --save-blend assets/source/mech_player_v12.blend

Inside Blender (MCP):
  import sys; sys.path.insert(0, "tools")
  import render_mech
  render_mech.run(look="blockout", out_dir="/tmp/mech_v12")
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402
import mechlib  # noqa: E402

PROJECT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def run(look="final", out_dir="/tmp/mech_v12", size=64, ss=4, dirs=8,
        save_blend=None, detail=None):
    if detail is None:
        detail = look != "blockout"

    mechlib.reset_scene()
    mechlib.setup_world()
    mats = mechlib.palette_materials(look=look)
    root = mechlib.build_mech(mats, detail=detail)
    root.name = "MECH_PLAYER_V12"

    cam, target, ortho, bbox = mechlib.setup_camera(size, ss, margin_px=3.5)
    mechlib.setup_render(size, ss)

    os.makedirs(out_dir, exist_ok=True)
    if save_blend:
        if not os.path.isabs(save_blend):
            save_blend = os.path.join(PROJECT, save_blend)
        os.makedirs(os.path.dirname(save_blend), exist_ok=True)
        bpy.ops.wm.save_as_mainfile(filepath=save_blend)

    print(f"MECH bbox x {bbox[0]:.3f}..{bbox[1]:.3f} "
          f"y {bbox[2]:.3f}..{bbox[3]:.3f} z {bbox[4]:.3f}..{bbox[5]:.3f}")
    print(f"MECH ortho {ortho:.3f} target {target}")

    paths = mechlib.render_directions(out_dir, "player", size=size, ss=ss,
                                      dirs=dirs)
    print(f"RENDER_DONE {len(paths)} frames -> {out_dir}/raw")
    return paths


def main():
    argv = sys.argv
    args = argv[argv.index("--") + 1:] if "--" in argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--look", default="final", choices=["final", "blockout"])
    parser.add_argument("--out", default="/tmp/mech_v12")
    parser.add_argument("--size", type=int, default=64)
    parser.add_argument("--ss", type=int, default=4)
    parser.add_argument("--dirs", type=int, default=8)
    parser.add_argument("--save-blend", default=None)
    parser.add_argument("--no-detail", action="store_true")
    ns = parser.parse_args(args)
    run(look=ns.look, out_dir=ns.out, size=ns.size, ss=ns.ss,
        dirs=ns.dirs, save_blend=ns.save_blend,
        detail=False if ns.no_detail else None)


if __name__ == "__main__":
    main()

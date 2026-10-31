"""Render an Iron Meridian mech turntable deterministically.

Blender CLI:
  blender -b --python tools/render_mech.py -- --look blockout \
      --out /tmp/mech_v12 --size 64 --ss 4 --build mk1 \
      --save-blend assets/source/mech_player_v12.blend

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


def parse_azimuth_bias(value, dirs):
    """Parse a scalar or comma-separated per-direction bias, in degrees."""
    if isinstance(value, str):
        parts = [part.strip() for part in value.split(",") if part.strip()]
        if not parts:
            raise ValueError("azimuth bias cannot be empty")
        biases = [float(part) for part in parts]
    elif isinstance(value, (int, float)):
        biases = [float(value)]
    else:
        biases = [float(v) for v in value]

    if len(biases) == 1:
        return biases[0]
    if len(biases) != dirs:
        raise ValueError(
            f"azimuth bias needs 1 or {dirs} values, got {len(biases)}")
    return biases


def run(look="final", out_dir="/tmp/mech_v12", size=64, ss=4, dirs=8,
        save_blend=None, detail=None, build="mk1", head=None, weapon=True,
        elevation=16.0, azimuth_bias=0.0, cycle=None, frame_count=1,
        anim_dirs="2,6"):
    if detail is None:
        detail = look != "blockout"

    azimuth_bias = parse_azimuth_bias(azimuth_bias, dirs)
    mechlib.reset_scene()
    mechlib.setup_world()
    mats = mechlib.palette_materials(look=look)
    root = mechlib.build_mech(mats, detail=detail, build=build, head=head,
                              weapon=weapon)
    root.name = "MECH_PLAYER_" + build.upper()

    # Side-view animation cycles only apply to mk2; mk1 stays static.
    groups = None
    P = None
    if cycle and build == "mk2":
        groups = {name: bpy.data.objects[gname] for name, gname in
                  (("torso", "G_TORSO"), ("arm_l", "G_ARM_L"),
                   ("arm_r", "G_ARM_R"), ("leg_l", "G_LEG_L"),
                   ("leg_r", "G_LEG_R"), ("pack", "G_PACK"))}
        P = mechlib.PROPORTIONS[build]
        anim_dir_list = [int(d.strip()) for d in anim_dirs.split(",") if d.strip()]
    else:
        anim_dir_list = []
        cycle = None

    cam, target, ortho, bbox = mechlib.setup_camera(
        size, ss, margin_px=3.5, dirs=dirs, elevation_deg=elevation,
        azimuth_bias=azimuth_bias)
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

    paths = mechlib.render_directions(
        out_dir, "player", size=size, ss=ss, dirs=dirs,
        elevation_deg=elevation, azimuth_bias=azimuth_bias,
        cycle=cycle, frame_count=frame_count, anim_dirs=anim_dir_list,
        groups=groups, P=P)
    if cycle:
        print(f"RENDER_DONE {len(paths)} frames -> {out_dir}/raw "
              f"(cycle {cycle}, {frame_count} frames, anim dirs {anim_dir_list}, "
              f"elevation {elevation:g} deg, bias {azimuth_bias})")
    else:
        print(f"RENDER_DONE {len(paths)} frames -> {out_dir}/raw "
              f"(elevation {elevation:g} deg, bias {azimuth_bias})")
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
    parser.add_argument("--build", default="mk1", choices=["mk1", "mk2"])
    parser.add_argument("--head", default=None,
                        choices=["box", "band", "slits"])
    parser.add_argument("--elevation", type=float, default=16.0,
                        help="camera elevation above the horizon, degrees")
    parser.add_argument("--azimuth-bias", default="0,0,-15,0,0,0,15,0",
                        metavar="DEG[,DEG...]",
                        help="one bias for every direction or one per direction "
                             "(default side-biased: dirs 2/6 at +/-15 deg for "
                             "3/4 side profiles; pass \"0\" for pure cardinal)")
    parser.add_argument("--anim-cycle", default=None,
                        choices=["idle", "walk", "attack"],
                        help="animation cycle for side-view dirs (idle 4 / "
                             "walk 8 / attack 4 frames)")
    parser.add_argument("--frame-count", type=int, default=1,
                        help="frames per animated direction (idle 4, walk 8, "
                             "attack 4)")
    parser.add_argument("--anim-dirs", default="2,6",
                        metavar="DIRS",
                        help="comma-separated direction indices to animate "
                             "(default 2,6 = side views)")
    ns = parser.parse_args(args)
    try:
        azimuth_bias = parse_azimuth_bias(ns.azimuth_bias, ns.dirs)
    except ValueError as exc:
        parser.error(str(exc))
    run(look=ns.look, out_dir=ns.out, size=ns.size, ss=ns.ss,
        dirs=ns.dirs, save_blend=ns.save_blend,
        detail=False if ns.no_detail else None, build=ns.build,
        head=ns.head, elevation=ns.elevation, azimuth_bias=azimuth_bias,
        cycle=ns.anim_cycle, frame_count=ns.frame_count, anim_dirs=ns.anim_dirs)


if __name__ == "__main__":
    main()

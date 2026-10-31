"""Render the Mk II camera-perspective probe variants.

Run headless from the repo root:
  blender -b --factory-startup --python tools/camera_probe.py -- \
      --out /tmp/mech_camera_probe

Five variants are written to <out>/<variant>/raw/ and described in
<out>/probe.json. All use final materials, the headless band cowl and no
rifle. Run tools/build_camera_probe_sheet.py afterward to postprocess and
assemble the review sheet.
"""

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import render_mech  # noqa: E402

PROJECT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

VARIANTS = [
    {
        "name": "A_elev12_bias0",
        "label": "A  elev 12, bias 0",
        "elevation": 12.0,
        "azimuth_bias": 0.0,
    },
    {
        "name": "B_elev16_bias0",
        "label": "B  elev 16, bias 0",
        "elevation": 16.0,
        "azimuth_bias": 0.0,
    },
    {
        "name": "C_elev20_bias0",
        "label": "C  elev 20, bias 0",
        "elevation": 20.0,
        "azimuth_bias": 0.0,
    },
    {
        "name": "D_elev16_biasm12",
        "label": "D  elev 16, all dirs -12",
        "elevation": 16.0,
        "azimuth_bias": -12.0,
    },
    {
        "name": "E_elev16_sidepair",
        "label": "E  elev 16, side pair -12/+12",
        "elevation": 16.0,
        "azimuth_bias": [0.0, 0.0, -12.0, 0.0, 0.0, 0.0, 12.0, 0.0],
    },
]


def main():
    argv = sys.argv
    args = argv[argv.index("--") + 1:] if "--" in argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="/tmp/mech_camera_probe")
    parser.add_argument("--size", type=int, default=64)
    parser.add_argument("--ss", type=int, default=4)
    parser.add_argument("--dirs", type=int, default=8)
    ns = parser.parse_args(args)
    if ns.dirs != 8:
        parser.error("the camera probe requires 8 directions")

    out_root = os.path.abspath(ns.out)
    os.makedirs(out_root, exist_ok=True)
    for variant in VARIANTS:
        print(f"PROBE {variant['label']}")
        render_mech.run(
            look="final",
            out_dir=os.path.join(out_root, variant["name"]),
            size=ns.size,
            ss=ns.ss,
            dirs=ns.dirs,
            build="mk2",
            head="band",
            weapon=False,
            elevation=variant["elevation"],
            azimuth_bias=variant["azimuth_bias"],
        )

    manifest = {
        "look": "final",
        "build": "mk2",
        "head": "band",
        "weapon": False,
        "size": ns.size,
        "ss": ns.ss,
        "dirs": ns.dirs,
        "variants": VARIANTS,
    }
    with open(os.path.join(out_root, "probe.json"), "w") as fh:
        json.dump(manifest, fh, indent=2)
    print(f"PROBE_DONE {len(VARIANTS)} variants -> {out_root}")


if __name__ == "__main__":
    main()

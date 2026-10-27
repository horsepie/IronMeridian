"""Deterministic Blender construction library for Iron Meridian mecha sprites.

Conventions:
  * 1 Blender unit ~= 15 px at the 64 px sprite scale (camera height 4.28 u).
  * The mech faces -Y. Feet sit on z = 0.
  * Azimuth 0 is the front view (camera at -Y).
  * All primitive dimensions are exact world units; never rely on the
    primitive_cube_add default size of 2.
"""

import bpy
import math
import os
import mathutils


# ----------------------------------------------------------------------------
# Scene
# ----------------------------------------------------------------------------

def reset_scene():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    for coll in (bpy.data.meshes, bpy.data.materials, bpy.data.lights,
                 bpy.data.cameras, bpy.data.curves):
        for item in list(coll):
            try:
                coll.remove(item)
            except Exception:
                pass
    for world in list(bpy.data.worlds):
        try:
            bpy.data.worlds.remove(world)
        except Exception:
            pass


def setup_world():
    world = bpy.data.worlds.new("World")
    bpy.context.scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.012, 0.016, 0.028, 1.0)
    bg.inputs["Strength"].default_value = 0.6
    out = nt.nodes.new("ShaderNodeOutputWorld")
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])


def srgb_to_linear(c):
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def hex_rgb(value):
    value = value.lstrip("#")
    return tuple(int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def hex_lin(value):
    return tuple(srgb_to_linear(c) for c in hex_rgb(value))


# ----------------------------------------------------------------------------
# Materials
# ----------------------------------------------------------------------------

def _clean_material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    return m, nt


def toon_material(name, stops):
    """stops: list of (position, sRGB hex). Constant bands, emission output."""
    m, nt = _clean_material(name)
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    base = hex_lin(stops[len(stops) // 2][1])
    bsdf.inputs["Base Color"].default_value = (*base, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.42
    try:
        bsdf.inputs["Specular IOR Level"].default_value = 0.55
    except Exception:
        pass
    s2r = nt.nodes.new("ShaderNodeShaderToRGB")
    nt.links.new(bsdf.outputs["BSDF"], s2r.inputs["Shader"])

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = 'CONSTANT'
    elems = ramp.color_ramp.elements
    elems[0].position = stops[0][0]
    elems[0].color = (*hex_lin(stops[0][1]), 1.0)
    elems[1].position = stops[1][0]
    elems[1].color = (*hex_lin(stops[1][1]), 1.0)
    for pos, color in stops[2:]:
        e = elems.new(pos)
        e.color = (*hex_lin(color), 1.0)
    nt.links.new(s2r.outputs["Color"], ramp.inputs["Fac"])

    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Strength"].default_value = 1.0
    nt.links.new(ramp.outputs["Color"], em.inputs["Color"])
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m


def simple_material(name, hex_color, rough=0.55):
    m, nt = _clean_material(name)
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*hex_lin(hex_color), 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return m


def emission_material(name, hex_color, strength=4.0):
    m, nt = _clean_material(name)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*hex_lin(hex_color), 1.0)
    em.inputs["Strength"].default_value = strength
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m


def palette_materials(look="final"):
    if look == "blockout":
        clay = simple_material("clay", "#9AA0A8", rough=0.6)
        return {k: clay for k in
                ("bone", "bone_dark", "orange", "gunmetal", "dark",
                 "metal", "glow", "glow_warm")}
    mats = {
        "bone": toon_material("bone", [
            (0.00, "#3D3A34"), (0.05, "#6B665B"), (0.11, "#8F8878"),
            (0.19, "#C9C0AE"), (0.29, "#E8E2D6"), (0.45, "#F7F3EA"),
        ]),
        "bone_dark": toon_material("bone_dark", [
            (0.00, "#2E2C28"), (0.05, "#55524A"), (0.12, "#7C7668"),
            (0.21, "#A9A28F"), (0.33, "#C9C0AE"),
        ]),
        "orange": toon_material("orange", [
            (0.00, "#3F1207"), (0.05, "#6E2110"), (0.11, "#A93416"),
            (0.19, "#C4401C"), (0.30, "#E8622A"), (0.46, "#FFA45C"),
        ]),
        "gunmetal": toon_material("gunmetal", [
            (0.00, "#0C0E11"), (0.05, "#1B1E23"), (0.11, "#2A2E35"),
            (0.19, "#3A3F46"), (0.30, "#555B63"), (0.46, "#6B7480"),
        ]),
        "dark": toon_material("dark", [
            (0.00, "#08090B"), (0.10, "#121418"), (0.20, "#1B1E23"),
            (0.36, "#2A2E35"),
        ]),
        "metal": toon_material("metal", [
            (0.00, "#22262B"), (0.06, "#3A3F46"), (0.13, "#555B63"),
            (0.22, "#7C858F"), (0.36, "#AEB6C0"),
        ]),
        "glow": emission_material("glow", "#6FF3FF", 1.0),
        "glow_warm": emission_material("glow_warm", "#FF7A2A", 1.0),
    }
    return mats


# ----------------------------------------------------------------------------
# Primitives (exact dimensions)
# ----------------------------------------------------------------------------

def _finish(obj, mat, bevel, parent):
    if obj.data.materials:
        obj.data.materials[0] = mat
    else:
        obj.data.materials.append(mat)
    if bevel > 0:
        bm = obj.modifiers.new("Bevel", 'BEVEL')
        bm.width = bevel
        bm.segments = 2
        bm.limit_method = 'ANGLE'
        bm.angle_limit = math.radians(30)
    if parent is not None:
        obj.parent = parent
        obj.matrix_parent_inverse = parent.matrix_world.inverted()
    return obj


def box(name, center, size, mat, rot=(0, 0, 0), bevel=0.0, parent=None):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler = rot
    return _finish(obj, mat, bevel, parent)


def cyl(name, center, radius, depth, mat, axis='Z', rot=None, bevel=0.0,
        parent=None, verts=12):
    rotation = (0.0, 0.0, 0.0)
    if rot is not None:
        rotation = rot
    elif axis == 'Y':
        rotation = (math.pi / 2.0, 0.0, 0.0)
    elif axis == 'X':
        rotation = (0.0, math.pi / 2.0, 0.0)
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius,
                                        depth=depth, location=center,
                                        rotation=rotation)
    obj = bpy.context.active_object
    obj.name = name
    return _finish(obj, mat, bevel, parent)


def sphere(name, center, radius, mat, parent=None, seg=12, rings=8):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=rings,
                                         radius=radius, location=center)
    obj = bpy.context.active_object
    obj.name = name
    return _finish(obj, mat, 0.0, parent)


def empty(name, location=(0, 0, 0), parent=None):
    obj = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(obj)
    obj.empty_display_size = 0.2
    obj.location = location
    if parent is not None:
        obj.parent = parent
        obj.matrix_parent_inverse = parent.matrix_world.inverted()
    return obj


def panel(name, center, size, mat, rot=(0, 0, 0), parent=None):
    return box(name, center, size, mat, rot=rot, bevel=0.006, parent=parent)


# ----------------------------------------------------------------------------
# Mech construction
# ----------------------------------------------------------------------------

def build_mech(mats, detail=True):
    """Heavy Armored Core frame, facing -Y, feet on z=0."""
    M = mats
    root = empty("MECH_ROOT")
    groups = {
        "torso": empty("G_TORSO", (0, 0, 2.40), root),
        "head": empty("G_HEAD", (0, 0, 3.52), root),
        "arm_l": empty("G_ARM_L", (0.62, 0, 2.95), root),
        "arm_r": empty("G_ARM_R", (-0.62, 0, 2.95), root),
        "leg_l": empty("G_LEG_L", (0.29, 0, 1.82), root),
        "leg_r": empty("G_LEG_R", (-0.29, 0, 1.82), root),
        "pack": empty("G_PACK", (0, 0.42, 3.0), root),
    }
    groups["arm_l"].rotation_euler = (0, math.radians(-6), 0)
    groups["arm_r"].rotation_euler = (0, math.radians(6), 0)

    # ---- pelvis / waist -----------------------------------------------------
    box("pelvis", (0, 0, 1.99), (0.70, 0.52, 0.32), M["gunmetal"],
        bevel=0.03, parent=groups["torso"])
    box("pelvis_front", (0, -0.24, 2.00), (0.44, 0.10, 0.26),
        M["bone_dark"], bevel=0.02, parent=groups["torso"])
    box("skirt_front_l", (0.17, -0.27, 1.86), (0.26, 0.08, 0.34),
        M["bone"], rot=(math.radians(-8), 0, 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_front_r", (-0.17, -0.27, 1.86), (0.26, 0.08, 0.34),
        M["bone"], rot=(math.radians(-8), 0, 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_side_l", (0.42, 0.0, 1.94), (0.10, 0.36, 0.38),
        M["bone_dark"], rot=(0, math.radians(-10), 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_side_r", (-0.42, 0.0, 1.94), (0.10, 0.36, 0.38),
        M["bone_dark"], rot=(0, math.radians(10), 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_rear", (0, 0.29, 1.92), (0.50, 0.09, 0.32),
        M["bone_dark"], bevel=0.02, parent=groups["torso"])

    cyl("spine", (0, 0.03, 2.27), 0.15, 0.32, M["dark"],
        parent=groups["torso"])
    for sx, tag in ((0.17, "l"), (-0.17, "r")):
        cyl("piston_" + tag, (sx, -0.09, 2.27), 0.038, 0.30, M["metal"],
            rot=(math.radians(7), 0, math.radians(5 if sx > 0 else -5)),
            parent=groups["torso"])
    box("belt", (0, -0.25, 2.22), (0.32, 0.07, 0.12), M["orange"],
        bevel=0.015, parent=groups["torso"])

    # ---- chest: wide carapace tapering to a narrow waist --------------------
    box("chest_lower", (0, 0, 2.65), (0.48, 0.52, 0.32), M["bone_dark"],
        bevel=0.035, parent=groups["torso"])
    box("chest_upper", (0, 0.01, 3.04), (0.88, 0.70, 0.48), M["bone"],
        bevel=0.045, parent=groups["torso"])
    box("chest_back", (0, 0.34, 3.08), (0.66, 0.16, 0.40), M["gunmetal"],
        bevel=0.02, parent=groups["torso"])
    box("chest_core", (0, -0.36, 3.06), (0.42, 0.14, 0.30), M["bone_dark"],
        bevel=0.025, parent=groups["torso"])
    box("cockpit", (0, -0.44, 3.09), (0.20, 0.04, 0.18), M["orange"],
        bevel=0.015, parent=groups["torso"])
    box("cockpit_glass", (0, -0.465, 3.10), (0.12, 0.015, 0.09),
        M["dark"], bevel=0.006, parent=groups["torso"])
    box("collar", (0, 0.02, 3.37), (0.54, 0.46, 0.12), M["gunmetal"],
        bevel=0.02, parent=groups["torso"])
    for sx, tag in ((0.50, "l"), (-0.50, "r")):
        cyl("shoulder_mount_" + tag, (sx, 0.02, 3.06), 0.15, 0.16,
            M["dark"], axis='X', parent=groups["torso"])
    for sx, tag in ((0.34, "l"), (-0.34, "r")):
        box("intake_" + tag, (sx, -0.31, 2.97), (0.15, 0.07, 0.24),
            M["dark"], bevel=0.012, parent=groups["torso"])
        for k in range(3):
            box(f"intake_slat_{tag}_{k}",
                (sx, -0.35, 2.88 + k * 0.075), (0.13, 0.02, 0.025),
                M["metal"], parent=groups["torso"])
    box("abdomen_grill", (0, -0.28, 2.62), (0.28, 0.06, 0.16),
        M["dark"], bevel=0.012, parent=groups["torso"])
    box("chest_vent_top", (0, -0.32, 3.24), (0.44, 0.07, 0.07),
        M["dark"], bevel=0.012, parent=groups["torso"])
    for sx, tag in ((0.34, "l"), (-0.34, "r")):
        box("chest_ramp_" + tag, (sx, 0.02, 3.24), (0.26, 0.54, 0.10),
            M["bone_dark"], rot=(0, math.radians(-18 * (1 if sx > 0 else -1)), 0),
            bevel=0.015, parent=groups["torso"])
    box("chest_ridge", (0, -0.37, 3.20), (0.26, 0.05, 0.16), M["bone"],
        bevel=0.015, parent=groups["torso"])

    # ---- head ---------------------------------------------------------------
    cyl("neck", (0, 0.02, 3.46), 0.10, 0.18, M["dark"],
        parent=groups["head"])
    box("head_main", (0, -0.03, 3.72), (0.36, 0.44, 0.44), M["bone"],
        bevel=0.025, parent=groups["head"])
    box("head_top", (0, -0.01, 3.955), (0.30, 0.38, 0.10), M["bone_dark"],
        bevel=0.015, parent=groups["head"])
    box("brow", (0, -0.245, 3.86), (0.34, 0.08, 0.10), M["bone_dark"],
        rot=(math.radians(10), 0, 0), bevel=0.012, parent=groups["head"])
    box("visor", (0, -0.25, 3.76), (0.30, 0.04, 0.10), M["glow"],
        bevel=0.005, parent=groups["head"])
    box("chin", (0, -0.20, 3.59), (0.28, 0.12, 0.12), M["gunmetal"],
        bevel=0.015, parent=groups["head"])
    box("head_crest", (0, -0.255, 3.55), (0.11, 0.03, 0.08), M["orange"],
        bevel=0.008, parent=groups["head"])
    for sx, tag in ((0.175, "l"), (-0.175, "r")):
        box("head_vent_" + tag, (sx, 0.04, 3.72), (0.04, 0.14, 0.16),
            M["dark"], bevel=0.006, parent=groups["head"])
    box("antenna", (-0.10, 0.15, 4.06), (0.018, 0.018, 0.28), M["metal"],
        rot=(math.radians(-24), 0, 0), parent=groups["head"])
    box("antenna_tip", (-0.10, 0.20, 4.19), (0.03, 0.03, 0.03),
        M["orange"], parent=groups["head"])

    # ---- pauldrons: layered, overhanging the upper arm ----------------------
    for sx, tag in ((0.64, "l"), (-0.64, "r")):
        sgn = 1 if sx > 0 else -1
        box("pauldron_" + tag, (sx, 0, 3.04), (0.52, 0.66, 0.36),
            M["bone"], rot=(0, math.radians(-8 * sgn), 0), bevel=0.045,
            parent=groups["torso"])
        box("pauldron_top_" + tag, (sx + 0.02 * sgn, 0.0, 3.26),
            (0.48, 0.58, 0.10), M["bone_dark"],
            rot=(0, math.radians(-8 * sgn), 0), bevel=0.02,
            parent=groups["torso"])
        box("pauldron_stripe_" + tag, (sx + 0.03 * sgn, -0.14, 3.31),
            (0.10, 0.28, 0.03), M["orange"],
            rot=(0, math.radians(-8 * sgn), 0), parent=groups["torso"])
        box("pauldron_low_" + tag, (sx + 0.03 * sgn, 0.0, 2.82),
            (0.44, 0.56, 0.26), M["bone_dark"],
            rot=(0, math.radians(-8 * sgn), 0), bevel=0.03,
            parent=groups["torso"])
        box("pauldron_rim_" + tag, (sx + 0.16 * sgn, -0.30, 3.04),
            (0.09, 0.06, 0.36), M["gunmetal"],
            rot=(0, math.radians(-8 * sgn), 0), bevel=0.012,
            parent=groups["torso"])

    # mech right (-X) pauldron: missile pod
    box("pod_base", (-0.66, 0.06, 3.38), (0.36, 0.46, 0.11), M["gunmetal"],
        bevel=0.02, parent=groups["torso"])
    for k, px in enumerate((-0.77, -0.66, -0.55)):
        cyl(f"pod_tube_{k}", (px, -0.17, 3.39), 0.038, 0.20, M["dark"],
            axis='Y', parent=groups["torso"])
        cyl(f"pod_tip_{k}", (px, -0.275, 3.39), 0.027, 0.02, M["glow_warm"],
            axis='Y', parent=groups["torso"])

    # ---- arms ---------------------------------------------------------------
    for sx, tag, grp in ((0.62, "l", groups["arm_l"]),
                         (-0.62, "r", groups["arm_r"])):
        sphere("shoulder_" + tag, (sx, 0, 2.96), 0.145, M["dark"], parent=grp)
        box("upper_arm_" + tag, (sx, 0, 2.70), (0.25, 0.30, 0.42),
            M["gunmetal"], bevel=0.025, parent=grp)
        box("upper_arm_fin_" + tag, (sx, 0.19, 2.72), (0.20, 0.08, 0.30),
            M["bone_dark"], bevel=0.015, parent=grp)
        sphere("elbow_" + tag, (sx, 0, 2.48), 0.135, M["dark"], parent=grp)
        box("forearm_" + tag, (sx, 0, 2.24), (0.34, 0.40, 0.54),
            M["bone"], bevel=0.03, parent=grp)
        box("forearm_plate_" + tag, (sx, -0.215, 2.26), (0.36, 0.05, 0.40),
            M["orange"], bevel=0.015, parent=grp)
        box("forearm_vent_" + tag, (sx, 0.215, 2.24), (0.26, 0.04, 0.30),
            M["dark"], bevel=0.012, parent=grp)
        box("fist_" + tag, (sx, -0.02, 1.90), (0.19, 0.24, 0.20),
            M["dark"], bevel=0.018, parent=grp)
        if detail:
            panel("forearm_panel_" + tag, (sx, -0.247, 2.18),
                  (0.22, 0.026, 0.06), M["gunmetal"], parent=grp)

    # ---- legs: thick columns with layered armour ---------------------------
    for sx, tag, grp in ((0.29, "l", groups["leg_l"]),
                         (-0.29, "r", groups["leg_r"])):
        sphere("hip_" + tag, (sx, 0, 1.82), 0.155, M["dark"], parent=grp)
        box("thigh_" + tag, (sx, -0.01, 1.48), (0.42, 0.46, 0.70),
            M["bone"], rot=(0, math.radians(2 * (1 if sx > 0 else -1)), 0),
            bevel=0.035, parent=grp)
        box("thigh_front_" + tag, (sx, -0.25, 1.52), (0.34, 0.07, 0.52),
            M["bone_dark"], bevel=0.02, parent=grp)
        box("thigh_side_" + tag, (sx + 0.20 * (1 if sx > 0 else -1), 0.0,
                                  1.50), (0.05, 0.34, 0.44),
            M["bone_dark"], bevel=0.015, parent=grp)
        sphere("knee_" + tag, (sx, 0, 1.08), 0.15, M["dark"], parent=grp)
        box("knee_cap_" + tag, (sx, -0.19, 1.10), (0.30, 0.18, 0.24),
            M["orange"], bevel=0.02, parent=grp)
        box("knee_guard_" + tag, (sx, -0.10, 1.24), (0.34, 0.22, 0.10),
            M["bone_dark"], rot=(math.radians(-12), 0, 0), bevel=0.015,
            parent=grp)
        box("shin_" + tag, (sx, 0, 0.66), (0.36, 0.42, 0.84), M["bone"],
            bevel=0.035, parent=grp)
        box("shin_guard_" + tag, (sx, -0.24, 0.70), (0.30, 0.10, 0.62),
            M["bone_dark"], rot=(math.radians(-7), 0, 0), bevel=0.02,
            parent=grp)
        box("shin_side_" + tag, (sx + 0.17 * (1 if sx > 0 else -1), 0.02,
                                 0.64), (0.05, 0.30, 0.50), M["bone_dark"],
            bevel=0.015, parent=grp)
        box("calf_thruster_" + tag, (sx, 0.24, 0.50), (0.18, 0.14, 0.26),
            M["gunmetal"], bevel=0.015, parent=grp)
        cyl("calf_nozzle_" + tag, (sx, 0.29, 0.36), 0.065, 0.10,
            M["glow_warm"], parent=grp)
        sphere("ankle_" + tag, (sx, 0.02, 0.26), 0.105, M["dark"], parent=grp)
        box("foot_" + tag, (sx, -0.08, 0.11), (0.40, 0.60, 0.20),
            M["gunmetal"], bevel=0.025, parent=grp)
        box("toe_" + tag, (sx, -0.36, 0.09), (0.34, 0.16, 0.14),
            M["orange"], bevel=0.02, parent=grp)
        box("heel_" + tag, (sx, 0.21, 0.11), (0.30, 0.12, 0.18),
            M["dark"], bevel=0.015, parent=grp)
        if detail:
            panel("shin_panel_" + tag, (sx, -0.299, 0.84),
                  (0.20, 0.026, 0.06), M["gunmetal"], parent=grp)
            panel("thigh_panel_" + tag, (sx, -0.295, 1.62),
                  (0.22, 0.026, 0.06), M["gunmetal"], parent=grp)

    # ---- backpack: thruster pods that break the shoulder line ---------------
    box("pack_main", (0, 0.46, 3.02), (0.64, 0.42, 0.58), M["gunmetal"],
        bevel=0.035, parent=groups["pack"])
    box("pack_top", (0, 0.46, 3.34), (0.54, 0.38, 0.10), M["bone_dark"],
        bevel=0.02, parent=groups["pack"])
    for sx, tag in ((0.22, "l"), (-0.22, "r")):
        cyl("thruster_" + tag, (sx, 0.60, 2.74), 0.125, 0.38, M["dark"],
            rot=(math.radians(20), 0, 0), parent=groups["pack"])
        cyl("thruster_glow_" + tag, (sx, 0.665, 2.60), 0.085, 0.04,
            M["glow_warm"], rot=(math.radians(20), 0, 0),
            parent=groups["pack"])
        box("radiator_" + tag, (sx + 0.19 * (1 if sx > 0 else -1), 0.42, 3.02),
            (0.05, 0.34, 0.40), M["bone_dark"], bevel=0.01,
            parent=groups["pack"])
    box("pack_antenna", (-0.26, 0.60, 3.62), (0.018, 0.018, 0.42), M["metal"],
        parent=groups["pack"])
    box("pack_antenna_tip", (-0.26, 0.60, 3.845), (0.035, 0.035, 0.04),
        M["glow"], parent=groups["pack"])
    box("pack_vent", (0, 0.68, 3.10), (0.36, 0.02, 0.14), M["dark"],
        parent=groups["pack"])
    box("pack_stripe", (0, 0.655, 3.25), (0.40, 0.025, 0.06), M["orange"],
        parent=groups["pack"])
    for k in range(3):
        box(f"pack_slat_{k}", (0, 0.695, 3.04 + k * 0.055),
            (0.32, 0.012, 0.028), M["metal"], parent=groups["pack"])

    # ---- shoulder cannon on the mech's right (-X) ---------------------------
    box("cannon_mount", (0.30, 0.30, 3.40), (0.16, 0.20, 0.16),
        M["dark"], bevel=0.015, parent=groups["pack"])
    box("cannon_body", (0.30, 0.05, 3.43), (0.17, 0.52, 0.19), M["gunmetal"],
        bevel=0.02, parent=groups["pack"])
    cyl("cannon_barrel", (0.30, -0.48, 3.45), 0.05, 0.55, M["metal"],
        axis='Y', parent=groups["pack"])
    box("cannon_brake", (0.30, -0.79, 3.45), (0.10, 0.12, 0.11),
        M["dark"], bevel=0.012, parent=groups["pack"])
    box("cannon_scope", (0.30, 0.0, 3.545), (0.06, 0.16, 0.05),
        M["dark"], bevel=0.008, parent=groups["pack"])

    # ---- rifle (mech right hand at x = -0.62) ------------------------------
    rx = -0.62
    box("rifle_receiver", (rx, -0.40, 1.94), (0.18, 0.70, 0.24), M["gunmetal"],
        bevel=0.02, parent=groups["arm_r"])
    box("rifle_stock", (rx, -0.01, 1.96), (0.14, 0.26, 0.18), M["dark"],
        bevel=0.012, parent=groups["arm_r"])
    cyl("rifle_barrel", (rx, -0.97, 1.95), 0.055, 0.52, M["metal"],
        axis='Y', parent=groups["arm_r"])
    box("rifle_muzzle", (rx, -1.25, 1.95), (0.12, 0.14, 0.13),
        M["dark"], bevel=0.012, parent=groups["arm_r"])
    box("rifle_mag", (rx, -0.30, 1.72), (0.10, 0.16, 0.28), M["dark"],
        rot=(math.radians(-10), 0, 0), bevel=0.01, parent=groups["arm_r"])
    box("rifle_scope", (rx, -0.46, 2.10), (0.07, 0.22, 0.08), M["dark"],
        bevel=0.008, parent=groups["arm_r"])
    box("rifle_grip", (rx, -0.30, 1.78), (0.06, 0.08, 0.13), M["dark"],
        rot=(math.radians(-15), 0, 0), parent=groups["arm_r"])
    box("rifle_rail", (rx, -0.44, 2.085), (0.035, 0.26, 0.025), M["metal"],
        parent=groups["arm_r"])

    # ---- greebles -----------------------------------------------------------
    if detail:
        for sx, tag in ((0.18, "l"), (-0.18, "r")):
            for k in range(2):
                cyl(f"bolt_chest_{tag}_{k}", (sx, -0.325, 2.52 + k * 0.12),
                    0.016, 0.012, M["metal"], axis='Y',
                    parent=groups["torso"])
        for sx, tag in ((0.64, "l"), (-0.64, "r")):
            cyl("pauldron_bolt_" + tag, (sx + 0.16 * (1 if sx > 0 else -1),
                                         -0.28, 3.20), 0.02, 0.012,
                M["metal"], axis='Y', parent=groups["torso"])

    return root


# ----------------------------------------------------------------------------
# Lighting and camera
# ----------------------------------------------------------------------------

LIGHTS = [
    ("key", 'SUN', (-4.5, -6.0, 5.5), 3.2, (1.0, 0.94, 0.84), 0.04),
    ("fill", 'AREA', (5.0, -4.0, 2.2), 90.0, (0.45, 0.60, 1.0), 3.0),
    ("rim", 'AREA', (0.5, 6.5, 4.0), 220.0, (1.0, 0.52, 0.26), 3.0),
    ("bounce", 'AREA', (0.0, -2.5, -2.0), 35.0, (0.50, 0.58, 0.72), 4.0),
]


def setup_lights(target_z):
    lights = []
    for name, kind, offset, energy, color, size in LIGHTS:
        data = bpy.data.lights.new(name, kind)
        data.energy = energy
        data.color = color
        if kind == 'AREA':
            data.size = size
        else:
            data.angle = 0.05
        obj = bpy.data.objects.new(name, data)
        bpy.context.collection.objects.link(obj)
        base = mathutils.Vector(offset)
        lights.append((obj, base, target_z))
    return lights


def aim(obj, target):
    direction = mathutils.Vector(target) - obj.location
    obj.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()


def update_light_rig(lights, azimuth, target):
    rot = mathutils.Matrix.Rotation(azimuth, 4, 'Z')
    for obj, base, target_z in lights:
        p = rot @ base
        obj.location = (target[0] + p.x, target[1] + p.y, target_z + p.z)
        aim(obj, target)


def world_bbox():
    pts = []
    for obj in bpy.data.objects:
        if obj.type != 'MESH':
            continue
        pts.extend(obj.matrix_world @ mathutils.Vector(c) for c in obj.bound_box)
    xs = [p.x for p in pts]
    ys = [p.y for p in pts]
    zs = [p.z for p in pts]
    return (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs))


def setup_camera(size, ss, margin_px=3.5):
    bbox = world_bbox()
    height = bbox[5] - bbox[4]
    width = bbox[1] - bbox[0]
    usable = size - 2.0 * margin_px
    scale_per_unit = usable / height
    ortho = max(height + 2.0 * margin_px / scale_per_unit,
                width + 2.0 * margin_px / scale_per_unit)
    target = ((bbox[0] + bbox[1]) / 2.0, (bbox[2] + bbox[3]) / 2.0,
              (bbox[4] + bbox[5]) / 2.0)

    cam_data = bpy.data.cameras.new("Camera")
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = ortho
    cam = bpy.data.objects.new("Camera", cam_data)
    bpy.context.collection.objects.link(cam)
    bpy.context.scene.camera = cam
    return cam, target, ortho, bbox


def place_camera(cam, target, azimuth, elevation_deg=12.0, distance=10.0):
    el = math.radians(elevation_deg)
    d = distance
    cam.location = (
        target[0] + math.sin(azimuth) * d * math.cos(el),
        target[1] - math.cos(azimuth) * d * math.cos(el),
        target[2] + d * math.sin(el),
    )
    aim(cam, target)


def setup_render(size, ss):
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = size * ss
    scene.render.resolution_y = size * ss
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.render.image_settings.color_depth = '8'
    try:
        scene.eevee.taa_render_samples = 4
    except Exception:
        pass
    try:
        scene.view_settings.view_transform = 'Standard'
    except Exception:
        pass
    try:
        scene.view_settings.look = 'None'
    except Exception:
        pass
    try:
        scene.view_settings.exposure = 0.0
        scene.view_settings.gamma = 1.0
    except Exception:
        pass


def render_directions(out_dir, variant, size=64, ss=4, dirs=8,
                      elevation_deg=12.0):
    raw_dir = os.path.join(out_dir, "raw")
    os.makedirs(raw_dir, exist_ok=True)
    scene = bpy.context.scene
    cam = scene.camera
    bbox = world_bbox()
    target = ((bbox[0] + bbox[1]) / 2.0, (bbox[2] + bbox[3]) / 2.0,
              (bbox[4] + bbox[5]) / 2.0)
    lights = setup_lights(target[2])
    paths = []
    for i in range(dirs):
        az = math.radians(i * 360.0 / dirs)
        place_camera(cam, target, az, elevation_deg=elevation_deg)
        update_light_rig(lights, az, target)
        path = os.path.join(raw_dir, f"{variant}_dir{i}.png")
        scene.render.filepath = path
        bpy.ops.render.render(write_still=True)
        paths.append(path)
    return paths

"""Deterministic Blender construction library for Iron Meridian mecha sprites.

Conventions:
  * 1 Blender unit ~= 13-15 px at the 64 px sprite scale. The ortho camera
    auto-frames the model bbox with a 3.5 px margin (setup_camera); never
    hardcode ortho_scale.
  * The mech faces -Y. Feet sit on z = 0. Azimuth 0 is the front view
    (camera at -Y looking +Y).
  * All primitive dimensions are exact world units (sizeof = full extents);
    never rely on the primitive_cube_add default size of 2.
  * Emissive materials must keep colour * strength within [0, 1] per
    channel, or the blown-out pixels snap to the wrong palette entry in
    post (historically the cyan visor mapped to bone white).

Layout: scene -> materials -> primitives -> build_mech -> camera/lights -> render.
"""

import bpy
import math
import os
import mathutils


# ----------------------------------------------------------------------------
# Scene
# ----------------------------------------------------------------------------

def reset_scene():
    """Delete all objects and purge meshes/materials/lights/cameras/worlds."""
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
    """Neutral dark world background. Deliberately no fog/volumetrics:
    film is transparent and alpha must stay clean for the outline pass."""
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
    """NPR material: Principled -> ShaderToRGB -> CONSTANT ColorRamp -> Emission.

    stops: [(position, sRGB hex), ...] ordered dark -> light. Positions live
    in the 0.00-0.46 range; higher positions make renders very dark (they
    cover the shader-to-RGB luminance range produced by the light rig).
    """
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
    """Plain Principled material (blockout clay, one flat colour)."""
    m, nt = _clean_material(name)
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*hex_lin(hex_color), 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return m


def emission_material(name, hex_color, strength=1.0):
    """Flat emissive material for visors/thruster glows.

    Keep colour * strength <= 1.0 per channel (in gamut). Strength >1 clips
    to near-white and the post-process palette snap then maps it to bone
    instead of the intended accent colour.
    """
    m, nt = _clean_material(name)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*hex_lin(hex_color), 1.0)
    em.inputs["Strength"].default_value = strength
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m


def palette_materials(look="final"):
    """Return the {name: material} dict used by build_mech.

    look='final'    -> 6-8 band toon materials + emissive glows (see palettes.py
                       for the matching 16-colour post-process palette).
    look='blockout' -> one flat gray clay material for every slot (silhouette work).
    """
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
    """Exact-dimension box: size=(X, Y, Z) full extents in world units.

    Built from primitive_cube_add(size=1) then scaled+applied, so unlike the
    v11 failure mode the default cube size can never double the dimensions.
    """
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler = rot
    return _finish(obj, mat, bevel, parent)


def cyl(name, center, radius, depth, mat, axis='Z', rot=None, bevel=0.0,
        parent=None, verts=12):
    """Cylinder of exact radius/depth along 'axis' ('X'/'Y'/'Z'); rot overrides."""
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
    """Low-poly UV sphere joint (12x8) to match the era's faceted joints."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=rings,
                                         radius=radius, location=center)
    obj = bpy.context.active_object
    obj.name = name
    return _finish(obj, mat, 0.0, parent)


def empty(name, location=(0, 0, 0), parent=None):
    """Pivot/group object. Parts parent to these (G_ARM_L, G_HEAD, ...) so
    animation can rotate a group around a proper joint. matrix_parent_inverse
    keeps part coordinates absolute (world space) despite parenting."""
    obj = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(obj)
    obj.empty_display_size = 0.2
    obj.location = location
    if parent is not None:
        obj.parent = parent
        obj.matrix_parent_inverse = parent.matrix_world.inverted()
    return obj


def panel(name, center, size, mat, rot=(0, 0, 0), parent=None):
    """Thin raised strip / panel line. Keep size Z and protrusion >= 0.05u:
    anything thinner averages into the armour at 64px and reads as noise."""
    return box(name, center, size, mat, rot=rot, bevel=0.006, parent=parent)


# ----------------------------------------------------------------------------
# Mech construction
# ----------------------------------------------------------------------------

# Key landmarks per build (see docs/ASSET_PIPELINE_HANDOFF.md sections 0.5/0.5b).
# build_mech_mk2 reads "mk2"; "mk1" documents the Mk I baseline for reference.
PROPORTIONS = {
    "mk1": {
        "body_height": 3.96,
        "stance": 0.29,
        "pauldron_center": 0.64,
        "pauldron_size": (0.52, 0.66, 0.36),
        "chest_upper": (0.88, 0.70, 0.48),
        "foot": (0.40, 0.60, 0.20),
        "shin_w": 0.36,
        "thigh_w": 0.42,
        "head": (0.36, 0.44, 0.44),
        "rifle_scale": 1.0,
    },
    "mk2": {
        "body_height": 3.00,
        "stance": 0.36,
        "pauldron_center": 0.88,
        "pauldron_size": (0.70, 0.88, 0.42),
        "chest_upper": (1.22, 1.06, 0.64),
        "foot": (0.54, 0.80, 0.26),
        "shin_w": 0.48,
        "thigh_w": 0.52,
        "head": (0.40, 0.48, 0.40),
        "rifle_scale": 1.25,
    },
}


def build_mech(mats, detail=True, build="mk1", head=None, weapon=True):
    """Dispatch: build="mk1" (v12-v14 baseline) or "mk2" (stocky, section 0.5b).

    head applies to mk2 only: "box" (distinct head), "band" (headless, single
    wide sensor band; default) or "slits" (headless, paired sensors). True maps
    to "box"; False/None to the build default. mk1 keeps its frozen head."""
    if build == "mk2":
        return build_mech_mk2(mats, detail=detail, head=head, weapon=weapon)
    return build_mech_mk1(mats, detail=detail)


def build_mech_mk1(mats, detail=True):
    """Construct the Mk I player mech; returns the MECH_ROOT empty.

    Conventions: faces -Y, feet on z=0, ~4.7u tall (Mk I). Groups (pivots for
    future animation): G_TORSO, G_HEAD, G_ARM_L/R, G_LEG_L/R, G_PACK.

    Part order: pelvis/skirt -> spine -> chest -> head -> pauldrons ->
    missile pod -> arms/forearms -> legs/feet -> backpack -> shoulder cannon
    -> rifle (baked into the right hand) -> greebles.

    detail=False skips panels and greebles for fast blockout iterations.
    """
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


def build_mech_mk2(mats, detail=True, head=None, weapon=True):
    """Construct the Mk II stocky player mech (handoff section 0.5b).

    Cybernator/walking-tank direction: short and wide, no human waist,
    oversized boots, flared shins, tall rear column with vents above the
    shoulder line. Same conventions as Mk I: faces -Y, feet on z=0, ~3.3u tall
    including the rear vents.

    head: "band" (default; headless - the chest carries the sensor "face"),
    "slits" (headless, paired sensors), or "box" (distinct head, kept as an
    option for boss/enemy variants). True maps to "box", False/None to "band".
    """
    if head is True:
        head = "box"
    if not head:
        head = "band"
    M = mats
    P = PROPORTIONS["mk2"]
    root = empty("MECH_ROOT")
    groups = {
        "torso": empty("G_TORSO", (0, 0, 2.00), root),
        "arm_l": empty("G_ARM_L", (0.88, 0, 2.62), root),
        "arm_r": empty("G_ARM_R", (-0.88, 0, 2.62), root),
        "leg_l": empty("G_LEG_L", (P["stance"], 0, 1.58), root),
        "leg_r": empty("G_LEG_R", (-P["stance"], 0, 1.58), root),
        "pack": empty("G_PACK", (0, 0.42, 2.50), root),
    }
    groups["arm_l"].rotation_euler = (0, math.radians(-6), 0)
    groups["arm_r"].rotation_euler = (0, math.radians(6), 0)

    # ---- pelvis / skirt: wide, armoured, no thin waist ----------------------
    box("pelvis", (0, 0, 1.75), (0.95, 0.60, 0.34), M["gunmetal"],
        bevel=0.04, parent=groups["torso"])
    box("pelvis_front", (0, -0.28, 1.76), (0.60, 0.10, 0.28),
        M["bone_dark"], bevel=0.02, parent=groups["torso"])
    box("skirt_front_l", (0.20, -0.33, 1.62), (0.30, 0.09, 0.38),
        M["bone"], rot=(math.radians(-8), 0, 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_front_r", (-0.20, -0.33, 1.62), (0.30, 0.09, 0.38),
        M["bone"], rot=(math.radians(-8), 0, 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_side_l", (0.50, 0.0, 1.64), (0.12, 0.50, 0.46),
        M["bone_dark"], rot=(0, math.radians(-10), 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_side_r", (-0.50, 0.0, 1.64), (0.12, 0.50, 0.46),
        M["bone_dark"], rot=(0, math.radians(10), 0), bevel=0.02,
        parent=groups["torso"])
    box("skirt_rear", (0, 0.34, 1.62), (0.64, 0.10, 0.36),
        M["bone_dark"], bevel=0.02, parent=groups["torso"])
    cyl("spine", (0, 0.03, 2.00), 0.20, 0.36, M["dark"],
        parent=groups["torso"])
    for sx, tag in ((0.24, "l"), (-0.24, "r")):
        cyl("piston_" + tag, (sx, -0.10, 2.00), 0.05, 0.34, M["metal"],
            rot=(math.radians(7), 0, math.radians(5 if sx > 0 else -5)),
            parent=groups["torso"])
    box("belt", (0, -0.34, 1.98), (0.44, 0.08, 0.14), M["orange"],
        bevel=0.015, parent=groups["torso"])

    # ---- chest: broad slab chest with a slight forward hunch ----------------
    box("chest_lower", (0, 0, 2.12), (0.78, 0.62, 0.34), M["bone_dark"],
        bevel=0.04, parent=groups["torso"])
    box("chest_upper", (0, 0.02, 2.60), P["chest_upper"], M["bone"],
        rot=(math.radians(-3), 0, math.radians(-14)), bevel=0.05,
        parent=groups["torso"])
    box("chest_back", (0, 0.58, 2.62), (0.88, 0.16, 0.52), M["gunmetal"],
        bevel=0.02, parent=groups["torso"])
    box("chest_ridge", (0, -0.55, 2.72), (0.30, 0.06, 0.30), M["bone"],
        bevel=0.015, parent=groups["torso"])
    box("cockpit", (-0.30, -0.55, 2.80), (0.26, 0.05, 0.20), M["orange"],
        bevel=0.015, parent=groups["torso"])
    box("cockpit_glass", (-0.30, -0.575, 2.82), (0.16, 0.015, 0.10),
        M["dark"], bevel=0.006, parent=groups["torso"])
    box("chest_lip", (0, -0.53, 2.90), (0.90, 0.09, 0.12), M["bone_dark"],
        bevel=0.02, parent=groups["torso"])
    box("collar", (0, 0.03, 2.96), (0.66, 0.56, 0.13), M["gunmetal"],
        bevel=0.02, parent=groups["torso"])
    for sx, tag in ((0.42, "l"), (-0.42, "r")):
        box("intake_" + tag, (sx, -0.52, 2.46), (0.18, 0.08, 0.30),
            M["dark"], bevel=0.012, parent=groups["torso"])
        for k in range(3):
            box(f"intake_slat_{tag}_{k}", (sx, -0.57, 2.36 + k * 0.09),
                (0.15, 0.02, 0.03), M["metal"], parent=groups["torso"])
    box("abdomen_grill", (0, -0.30, 2.16), (0.34, 0.06, 0.18),
        M["dark"], bevel=0.012, parent=groups["torso"])

    # ---- head / cowl --------------------------------------------------------
    if head == "box":
        groups["head"] = empty("G_HEAD", (0, 0, 2.72), root)
        cyl("neck", (0, 0.02, 2.70), 0.12, 0.16, M["dark"],
            parent=groups["head"])
        box("head_main", (0, -0.04, 2.82), P["head"], M["bone"],
            bevel=0.03, parent=groups["head"])
        box("head_top", (0, -0.02, 3.04), (0.34, 0.42, 0.10),
            M["bone_dark"], bevel=0.015, parent=groups["head"])
        box("brow", (0, -0.27, 2.93), (0.38, 0.08, 0.10), M["bone_dark"],
            rot=(math.radians(10), 0, 0), bevel=0.012,
            parent=groups["head"])
        box("visor", (0, -0.62, 2.83), (0.32, 0.10, 0.11), M["glow"],
            bevel=0.005, parent=groups["head"])
        box("chin", (0, -0.22, 2.66), (0.30, 0.12, 0.12), M["gunmetal"],
            bevel=0.015, parent=groups["head"])
        for sx, tag in ((0.205, "l"), (-0.205, "r")):
            box("head_vent_" + tag, (sx, 0.04, 2.82), (0.045, 0.16, 0.18),
                M["dark"], bevel=0.006, parent=groups["head"])
        box("crest", (0, -0.05, 3.115), (0.09, 0.22, 0.07), M["orange"],
            rot=(math.radians(-18), 0, 0), bevel=0.01,
            parent=groups["head"])
        box("antenna", (-0.13, 0.10, 3.14), (0.018, 0.018, 0.26),
            M["metal"], rot=(math.radians(-22), 0, 0),
            parent=groups["head"])
        box("antenna_tip", (-0.13, 0.15, 3.26), (0.032, 0.032, 0.032),
            M["orange"], parent=groups["head"])
    else:
        # headless: the chest top continues into one cowl mass; the sensor
        # "face" lives on the cowl front so cyan stays a front-view accent.
        box("cowl", (0, 0.01, 3.00), (0.78, 1.00, 0.22), M["bone"],
            bevel=0.035, rot=(math.radians(8), 0, math.radians(-12)),
            parent=groups["torso"])
        box("cowl_top", (0, 0.01, 3.13), (0.60, 0.84, 0.08),
            M["bone_dark"], bevel=0.02,
            rot=(math.radians(8), 0, math.radians(-12)),
            parent=groups["torso"])
        box("cowl_brow", (0, -0.50, 3.13), (0.56, 0.05, 0.06),
            M["bone_dark"], bevel=0.012, parent=groups["torso"])
        if head == "slits":
            for sx, tag in ((0.14, "l"), (-0.14, "r")):
                box("sensor_" + tag, (sx, -0.50, 3.02), (0.16, 0.05, 0.10),
                    M["glow"], bevel=0.005, parent=groups["torso"])
            box("sensor_ridge", (0, -0.50, 3.02), (0.06, 0.05, 0.12),
                M["bone_dark"], bevel=0.01, parent=groups["torso"])
        else:
            box("sensor_visor", (0, -0.50, 3.02), (0.52, 0.05, 0.12),
                M["glow"], bevel=0.008, parent=groups["torso"])
        for sx, tag in ((0.40, "l"), (-0.40, "r")):
            box("cowl_vent_" + tag, (sx, 0.05, 3.02), (0.05, 0.28, 0.16),
                M["dark"], bevel=0.006, parent=groups["torso"])
        box("cowl_dish", (0.20, 0.52, 3.16), (0.14, 0.14, 0.05),
            M["gunmetal"], bevel=0.01, parent=groups["torso"])

    # ---- pauldrons: huge slabs overhanging the short arms -------------------
    for sx, tag in ((P["pauldron_center"], "l"),
                    (-P["pauldron_center"], "r")):
        sgn = 1 if sx > 0 else -1
        box("pauldron_" + tag, (sx, 0, 2.72), P["pauldron_size"],
            M["bone"], rot=(0, math.radians(-8 * sgn), 0), bevel=0.05,
            parent=groups["torso"])
        box("pauldron_top_" + tag, (sx + 0.02 * sgn, 0.0, 2.95),
            (0.62, 0.78, 0.11), M["bone_dark"],
            rot=(0, math.radians(-8 * sgn), 0), bevel=0.02,
            parent=groups["torso"])
        box("pauldron_stripe_" + tag, (sx + 0.03 * sgn, -0.18, 3.02),
            (0.12, 0.30, 0.032), M["orange"],
            rot=(0, math.radians(-8 * sgn), 0), parent=groups["torso"])
        box("pauldron_low_" + tag, (sx + 0.03 * sgn, 0.0, 2.46),
            (0.56, 0.74, 0.28), M["bone_dark"],
            rot=(0, math.radians(-8 * sgn), 0), bevel=0.035,
            parent=groups["torso"])
        box("pauldron_rim_" + tag, (sx + 0.19 * sgn, -0.42, 2.72),
            (0.10, 0.06, 0.40), M["gunmetal"],
            rot=(0, math.radians(-8 * sgn), 0), bevel=0.012,
            parent=groups["torso"])
        # Orange side-stripe on the pauldron outer face: dir2 (+X camera) and
        # dir6 (-X camera) see this directly at the silhouette edge. Gate:
        # orange in every direction at 48px.
        box("pauldron_side_stripe_" + tag,
            (sx + 0.35 * sgn, -0.10, 2.90),
            (0.08, 0.60, 0.30), M["orange"],
            rot=(0, math.radians(-8 * sgn), 0), parent=groups["torso"])

    # mech right (-X) pauldron: missile pod
    box("pod_base", (-0.90, 0.05, 3.07), (0.46, 0.62, 0.12), M["gunmetal"],
        bevel=0.02, parent=groups["torso"])
    for k, px in enumerate((-1.02, -0.90, -0.78)):
        cyl(f"pod_tube_{k}", (px, -0.34, 3.07), 0.045, 0.24, M["dark"],
            axis='Y', parent=groups["torso"])
        cyl(f"pod_tip_{k}", (px, -0.465, 3.07), 0.032, 0.02, M["glow_warm"],
            axis='Y', parent=groups["torso"])

    # ---- arms: short and thick, big fists -----------------------------------
    for sx, tag, grp in ((0.88, "l", groups["arm_l"]),
                         (-0.88, "r", groups["arm_r"])):
        sphere("shoulder_" + tag, (sx, 0, 2.60), 0.165, M["dark"], parent=grp)
        box("upper_arm_" + tag, (sx, 0, 2.34), (0.30, 0.36, 0.44),
            M["gunmetal"], bevel=0.03, parent=grp)
        box("upper_arm_fin_" + tag, (sx, 0.21, 2.36), (0.24, 0.08, 0.32),
            M["bone_dark"], bevel=0.015, parent=grp)
        sphere("elbow_" + tag, (sx, 0, 2.08), 0.155, M["dark"], parent=grp)
        box("forearm_" + tag, (sx, 0, 1.82), (0.42, 0.50, 0.56),
            M["bone"], bevel=0.04, parent=grp)
        box("forearm_plate_" + tag, (sx, -0.27, 1.84), (0.44, 0.06, 0.42),
            M["orange"], bevel=0.02, parent=grp)
        box("forearm_vent_" + tag, (sx, 0.27, 1.82), (0.30, 0.05, 0.32),
            M["dark"], bevel=0.012, parent=grp)
        box("fist_" + tag, (sx, -0.03, 1.48), (0.23, 0.30, 0.24),
            M["dark"], bevel=0.02, parent=grp)
        if detail:
            panel("forearm_panel_" + tag, (sx, -0.305, 1.79),
                  (0.26, 0.026, 0.07), M["gunmetal"], parent=grp)
    # Offset arms for side-view readability: weapon arm braced forward (+Y),
    # trailing arm back (-Y).  +/-0.62u ~= +/-9px at 64px; keeps dir0/dir4 true
    # cardinal while dir2/dir6 present a clear profile pose with weapon mass.
    groups["arm_l"].location = (0.88, 0.62, 2.62)
    groups["arm_r"].location = (-0.88, -0.62, 2.62)

    # ---- legs: massive columns, flared shins, oversized boots ---------------
    for sx, tag, grp in ((P["stance"], "l", groups["leg_l"]),
                         (-P["stance"], "r", groups["leg_r"])):
        # Side-view stride: leading leg well forward (+Y on dir2), trailing leg
        # back (-Y).  At 90/270 this reads as a Mario/Sonic-style profile stride
        # instead of a flat slab edge-on.  +/-0.62u ~= +/-9px at 64px sprite scale.
        leg_y = 0.62 if sx > 0 else -0.62
        sphere("hip_" + tag, (sx, 0, 1.58), 0.175, M["dark"], parent=grp)
        box("thigh_" + tag, (sx, -0.01, 1.31), (P["thigh_w"], 0.62, 0.54),
            M["bone"], rot=(0, math.radians(2 * (1 if sx > 0 else -1)), 0),
            bevel=0.04, parent=grp)
        box("thigh_front_" + tag, (sx, -0.34, 1.34), (0.42, 0.08, 0.42),
            M["bone_dark"], bevel=0.02, parent=grp)
        box("thigh_side_" + tag, (sx + 0.26 * (1 if sx > 0 else -1), 0.0,
                                  1.33), (0.06, 0.40, 0.40),
            M["bone_dark"], bevel=0.015, parent=grp)
        sphere("knee_" + tag, (sx, 0, 1.02), 0.17, M["dark"], parent=grp)
        box("knee_cap_" + tag, (sx, -0.22, 1.04), (0.36, 0.20, 0.26),
            M["orange"], bevel=0.025, parent=grp)
        box("knee_guard_" + tag, (sx, -0.12, 1.17), (0.40, 0.24, 0.12),
            M["bone_dark"], rot=(math.radians(-12), 0, 0), bevel=0.015,
            parent=grp)
        box("shin_" + tag, (sx, 0, 0.62), (P["shin_w"], 0.54, 0.78),
            M["bone"], bevel=0.04, parent=grp)
        box("shin_guard_" + tag, (sx, -0.31, 0.66), (0.40, 0.11, 0.58),
            M["bone_dark"], rot=(math.radians(-7), 0, 0), bevel=0.025,
            parent=grp)
        box("shin_flare_" + tag, (sx, 0.01, 0.38), (0.58, 0.62, 0.20),
            M["bone_dark"], bevel=0.03, parent=grp)
        box("shin_side_" + tag, (sx + 0.24 * (1 if sx > 0 else -1), 0.02,
                                 0.60), (0.06, 0.34, 0.46),
            M["bone_dark"], bevel=0.015, parent=grp)
        # Orange top-stripe on the shin flare top surface (+Z faces are visible
        # from the elevated side camera at dir2/dir6). Stays within the body
        # silhouette so front view keeps a single component.
        box("shin_top_stripe_" + tag,
            (sx, 0.30, 0.55),
            (0.50, 0.10, 0.04), M["orange"], parent=grp)
        # Large orange outer-shin panel facing the side camera (dir2 +X / dir6 -X).
        # 0.80u wide facing outward so interior output pixels are pure bright
        # orange after 48px BOX downsampling (gate needs r>150). Stays within
        # silhouette margins (mech bbox x ~±1.26u, panel edge ~±0.75u).
        sgn = 1 if sx > 0 else -1
        box("shin_outer_panel_" + tag,
            (sx + 0.15 * sgn, 0.02, 0.55),
            (0.80, 0.60, 0.70), M["orange"], parent=grp)
        box("calf_thruster_" + tag, (sx, 0.27, 0.46), (0.22, 0.16, 0.28),
            M["gunmetal"], bevel=0.015, parent=grp)
        cyl("calf_nozzle_" + tag, (sx, 0.33, 0.30), 0.075, 0.10,
            M["glow_warm"], parent=grp)
        sphere("ankle_" + tag, (sx, 0.02, 0.22), 0.115, M["dark"], parent=grp)
        box("foot_" + tag, (sx, -0.10, 0.13), P["foot"], M["gunmetal"],
            bevel=0.03, parent=grp)
        box("toe_" + tag, (sx, -0.46, 0.11), (0.46, 0.18, 0.16),
            M["orange"], bevel=0.025, parent=grp)
        box("heel_" + tag, (sx, 0.24, 0.13), (0.42, 0.14, 0.22),
            M["dark"], bevel=0.015, parent=grp)
        if detail:
            panel("shin_panel_" + tag, (sx, -0.375, 0.80),
                  (0.26, 0.026, 0.07), M["gunmetal"], parent=grp)
            panel("thigh_panel_" + tag, (sx, -0.39, 1.44),
                  (0.28, 0.026, 0.07), M["gunmetal"], parent=grp)
        grp.location = (sx, leg_y, 1.58)

    # ---- backpack: tall rear column + vents above the shoulder line ---------
    box("pack_main", (0, 0.47, 2.44), (0.88, 1.00, 0.60), M["gunmetal"],
        bevel=0.04, rot=(0, 0, math.radians(-8)),
        parent=groups["pack"])
    box("pack_column", (0, 0.48, 2.84), (0.46, 0.90, 0.78),
        M["bone_dark"], bevel=0.04, rot=(0, 0, math.radians(-8)),
        parent=groups["pack"])
    box("column_fin", (0, 0.48, 3.24), (0.34, 0.42, 0.08), M["gunmetal"],
        bevel=0.015, parent=groups["pack"])
    for sx, tag in ((0.34, "l"), (-0.34, "r")):
        box("vent_stack_" + tag, (sx, 0.46, 3.02), (0.22, 0.42, 0.34),
            M["bone_dark"], bevel=0.02, parent=groups["pack"])
        for k in range(3):
            box(f"vent_slat_{tag}_{k}", (sx, 0.685, 2.94 + k * 0.09),
                (0.16, 0.02, 0.05), M["dark"], parent=groups["pack"])
    for sx, tag in ((0.30, "l"), (-0.30, "r")):
        cyl("thruster_" + tag, (sx, 0.72, 2.20), 0.14, 0.44, M["dark"],
            rot=(math.radians(20), 0, 0), parent=groups["pack"])
        cyl("thruster_glow_" + tag, (sx, 0.795, 2.02), 0.095, 0.04,
            M["glow_warm"], rot=(math.radians(20), 0, 0),
            parent=groups["pack"])
    box("pack_stripe", (0, 0.775, 2.60), (0.44, 0.03, 0.07), M["orange"],
        parent=groups["pack"])
    for k in range(3):
        box(f"pack_slat_{k}", (0, 0.79, 2.32 + k * 0.06),
            (0.36, 0.012, 0.03), M["metal"], parent=groups["pack"])
    box("pack_antenna", (-0.30, 0.72, 3.00), (0.018, 0.018, 0.42),
        M["metal"], parent=groups["pack"])
    box("pack_antenna_tip", (-0.30, 0.72, 3.235), (0.035, 0.035, 0.04),
        M["glow"], parent=groups["pack"])

    # ---- shoulder cannon on the mech's left (+X) ----------------------------
    box("cannon_mount", (0.52, 0.30, 3.16), (0.18, 0.22, 0.18),
        M["dark"], bevel=0.015, parent=groups["pack"])
    box("cannon_body", (0.52, 0.06, 3.20), (0.20, 0.58, 0.22),
        M["gunmetal"], bevel=0.02, parent=groups["pack"])
    cyl("cannon_barrel", (0.52, -0.47, 3.22), 0.06, 0.60, M["metal"],
        axis='Y', parent=groups["pack"])
    box("cannon_brake", (0.52, -0.82, 3.22), (0.12, 0.14, 0.13),
        M["dark"], bevel=0.012, parent=groups["pack"])
    box("cannon_scope", (0.52, 0.02, 3.34), (0.07, 0.18, 0.06),
        M["dark"], bevel=0.008, parent=groups["pack"])

    # ---- rifle (mech right hand at x = -0.88), scaled 1.25x -----------------
    # weapon=False omits the rifle: the game draws it as a separate rotating
    # overlay (it aims with the mouse/stick), so body sprites ship without it.
    if not weapon:
        return _mk2_greebles(groups, M, detail)

    rx = -0.88
    box("rifle_receiver", (rx, -0.50, 1.82), (0.22, 0.88, 0.30),
        M["gunmetal"], bevel=0.025, parent=groups["arm_r"])
    box("rifle_stock", (rx, -0.02, 1.84), (0.16, 0.32, 0.22), M["dark"],
        bevel=0.015, parent=groups["arm_r"])
    cyl("rifle_barrel", (rx, -1.28, 1.84), 0.068, 0.70, M["metal"],
        axis='Y', parent=groups["arm_r"])
    box("rifle_muzzle", (rx, -1.66, 1.84), (0.14, 0.18, 0.15),
        M["dark"], bevel=0.015, parent=groups["arm_r"])
    box("rifle_mag", (rx, -0.36, 1.52), (0.12, 0.20, 0.36), M["dark"],
        rot=(math.radians(-10), 0, 0), bevel=0.012, parent=groups["arm_r"])
    box("rifle_scope", (rx, -0.56, 2.02), (0.08, 0.26, 0.09), M["dark"],
        bevel=0.008, parent=groups["arm_r"])
    box("rifle_grip", (rx, -0.34, 1.60), (0.07, 0.09, 0.15), M["dark"],
        rot=(math.radians(-15), 0, 0), bevel=0.01, parent=groups["arm_r"])
    box("rifle_rail", (rx, -0.54, 2.00), (0.04, 0.30, 0.03), M["metal"],
        parent=groups["arm_r"])

    # ---- greebles -----------------------------------------------------------
    return _mk2_greebles(groups, M, detail)


def _mk2_greebles(groups, M, detail):
    """Shared finishing greebles; called at the end of build_mech_mk2 (both
    with and without the rifle)."""
    if detail:
        for sx, tag in ((0.20, "l"), (-0.20, "r")):
            for k in range(2):
                cyl(f"bolt_chest_{tag}_{k}", (sx, -0.415, 2.44 + k * 0.14),
                    0.018, 0.012, M["metal"], axis='Y',
                    parent=groups["torso"])
        for sx, tag in ((0.88, "l"), (-0.88, "r")):
            cyl("pauldron_bolt_" + tag, (sx + 0.20 * (1 if sx > 0 else -1),
                                         -0.48, 2.88), 0.022, 0.012,
                M["metal"], axis='Y', parent=groups["torso"])
        for k in range(2):
            cyl(f"column_rivet_{k}", (-0.12, 0.70, 2.55 + k * 0.18),
                0.016, 0.012, M["metal"], axis='Y', parent=groups["pack"])
    return groups["torso"].parent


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
    """Camera-relative 4-light rig (see LIGHTS): key sun, cool fill, warm rim,
    dim bounce. update_light_rig() rotates the whole rig with the azimuth so
    every direction renders with identical lighting."""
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
    """Point an object's -Z axis at target (camera/light aim helper)."""
    direction = mathutils.Vector(target) - obj.location
    obj.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()


def update_light_rig(lights, azimuth, target):
    """Rotate the whole light rig around Z by azimuth and re-aim every light."""
    rot = mathutils.Matrix.Rotation(azimuth, 4, 'Z')
    for obj, base, target_z in lights:
        p = rot @ base
        obj.location = (target[0] + p.x, target[1] + p.y, target_z + p.z)
        aim(obj, target)


def world_points():
    """World-space bound-box corners of every mesh object (framing input)."""
    pts = []
    for obj in bpy.data.objects:
        if obj.type != 'MESH':
            continue
        pts.extend(obj.matrix_world @ mathutils.Vector(c) for c in obj.bound_box)
    return pts


def world_bbox():
    """(min_x, max_x, min_y, max_y, min_z, max_z) over all mesh objects."""
    pts = world_points()
    xs = [p.x for p in pts]
    ys = [p.y for p in pts]
    zs = [p.z for p in pts]
    return (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs))


def azimuth_angles(dirs, azimuth_bias=0.0):
    """Render azimuths in radians, with optional per-direction bias in degrees.

    azimuth_bias may be a scalar (applied to every direction) or a sequence
    with one value per direction. The same list is used by setup_camera and
    render_directions so framing always matches the biased views.
    """
    if isinstance(azimuth_bias, (int, float)):
        biases = [float(azimuth_bias)] * dirs
    else:
        biases = [float(b) for b in azimuth_bias]
        if len(biases) == 1:
            biases *= dirs
        elif len(biases) != dirs:
            raise ValueError(
                f"azimuth bias needs 1 or {dirs} values, got {len(biases)}")
    return [2.0 * math.pi * k / dirs + math.radians(bias)
            for k, bias in enumerate(biases)]


def setup_camera(size, ss, margin_px=3.5, dirs=8, elevation_deg=16.0,
                 azimuth_bias=0.0):
    """Ortho camera auto-framed from projected extents (no hardcoded scale).

    Returns (cam, target, ortho, bbox). The frame must fit every corner point
    in every rendered azimuth, including the camera tilt (fixed elevation)
    and any per-direction azimuth bias, with at least margin_px transparent
    pixels on all sides - the v11 crop and the Mk II first-blockout top-edge
    clip both came from ignoring projection.
    """
    bbox = world_bbox()
    target = ((bbox[0] + bbox[1]) / 2.0, (bbox[2] + bbox[3]) / 2.0,
              (bbox[4] + bbox[5]) / 2.0)
    el = math.radians(elevation_deg)
    pts = world_points()
    half = 0.0
    for az in azimuth_angles(dirs, azimuth_bias):
        ca, sa = math.cos(az), math.sin(az)
        for p in pts:
            dx, dy, dz = (p.x - target[0], p.y - target[1], p.z - target[2])
            v = (dy * ca - dx * sa) * math.sin(el) + dz * math.cos(el)
            h = dx * ca + dy * sa
            half = max(half, abs(v), abs(h))
    ortho = 2.0 * half / (1.0 - 2.0 * margin_px / size)

    cam_data = bpy.data.cameras.new("Camera")
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = ortho
    cam = bpy.data.objects.new("Camera", cam_data)
    bpy.context.collection.objects.link(cam)
    bpy.context.scene.camera = cam
    return cam, target, ortho, bbox


def place_camera(cam, target, azimuth, elevation_deg=16.0, distance=10.0):
    """Azimuth 0 = front (camera at -Y); positive azimuth orbits toward +X."""
    el = math.radians(elevation_deg)
    d = distance
    cam.location = (
        target[0] + math.sin(azimuth) * d * math.cos(el),
        target[1] - math.cos(azimuth) * d * math.cos(el),
        target[2] + d * math.sin(el),
    )
    aim(cam, target)


def setup_render(size, ss):
    """EEVEE, transparent film, Standard view transform, flat exposure.
    Resolution = size * ss (4x supersample); downsample in post."""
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


def _mk2_animate(cycle, frame, frame_count, groups, P):
    """Pose leg/arm/torso groups for side-view animation cycle frame.

    Applied after build_mech_mk2; moving group empties re-evaluates the
    parented-part hierarchy at render time, so children follow automatically.

    cycle: "idle" (4 frames), "walk" (8 frames), "attack" (4 frames)
    frame: 0-based frame index within the cycle
    """
    t = 2.0 * math.pi * frame / frame_count
    if cycle == "idle":
        # Subtle breathing bob; gentle weight shift side to side.
        bob = math.sin(t) * 0.025
        groups["torso"].location = (0.0, math.sin(t) * 0.03, 2.00 + bob)
        groups["arm_l"].location = (0.88, 0.35 + math.sin(t) * 0.06, 2.62 + bob)
        groups["arm_r"].location = (-0.88, -0.35 - math.sin(t) * 0.06, 2.62 + bob)
        groups["leg_l"].location = (P["stance"], 0.45, 1.58 + bob)
        groups["leg_r"].location = (-P["stance"], -0.45, 1.58 + bob)
    elif cycle == "walk":
        # 8-frame walk cycle: legs swing fore/aft, arms swing opposite,
        # body bobs down on passing (legs together), up on stride (legs apart).
        swing = math.sin(t)
        groups["leg_l"].location = (P["stance"], 0.45 + swing * 0.40, 1.58)
        groups["leg_r"].location = (-P["stance"], -0.45 - swing * 0.40, 1.58)
        groups["arm_l"].location = (0.88, 0.35 - swing * 0.30, 2.62)
        groups["arm_r"].location = (-0.88, -0.35 + swing * 0.30, 2.62)
        bob = abs(math.sin(t)) * 0.05
        groups["torso"].location = (0.0, 0.0, 2.00 - bob)
        groups["arm_l"].location = (groups["arm_l"].location[0],
                                    groups["arm_l"].location[1], 2.62 - bob)
        groups["arm_r"].location = (groups["arm_r"].location[0],
                                    groups["arm_r"].location[1], 2.62 - bob)
    elif cycle == "attack":
        # 4-frame quick forward recoil then return (peak at frame 1).
        recoil = math.sin(t) * 0.15
        groups["torso"].location = (0.0, recoil, 2.00)
        groups["arm_l"].location = (0.88, 0.35 + recoil * 0.6, 2.62)
        groups["arm_r"].location = (-0.88, -0.35 - recoil * 0.6, 2.62)
    # "static" (None) leaves groups at their build-time locations.


def render_directions(out_dir, variant, size=64, ss=4, dirs=8,
                      elevation_deg=16.0, azimuth_bias=0.0,
                      cycle=None, frame_count=1, anim_dirs=None,
                      groups=None, P=None):
    """Render `dirs` azimuths into out_dir/raw/{variant}_dir{i}[_f{k}].png.

    Camera and light rig rotate together, so lighting is consistent per
    direction. Uses the pre-placed scene camera from setup_camera. The
    azimuth_bias values must match the ones used for framing.

    If cycle is set, the mech is re-posed per frame via _mk2_animate and
    only dirs in anim_dirs get multiple frames; other dirs render a single
    static frame (frame 0). groups and P are required when cycle is set.
    """
    raw_dir = os.path.join(out_dir, "raw")
    os.makedirs(raw_dir, exist_ok=True)
    scene = bpy.context.scene
    cam = scene.camera
    bbox = world_bbox()
    target = ((bbox[0] + bbox[1]) / 2.0, (bbox[2] + bbox[3]) / 2.0,
              (bbox[4] + bbox[5]) / 2.0)
    lights = setup_lights(target[2])
    anim_set = set(anim_dirs or ())
    paths = []
    for i, az in enumerate(azimuth_angles(dirs, azimuth_bias)):
        place_camera(cam, target, az, elevation_deg=elevation_deg)
        update_light_rig(lights, az, target)
        frame_count_i = frame_count if (cycle and i in anim_set) else 1
        for k in range(frame_count_i):
            if cycle:
                _mk2_animate(cycle, k, frame_count_i, groups, P)
            path = os.path.join(raw_dir,
                                f"{variant}_dir{i}" +
                                (f"_f{k}" if frame_count_i > 1 else "") + ".png")
            scene.render.filepath = path
            bpy.ops.render.render(write_still=True)
            paths.append(path)
    return paths

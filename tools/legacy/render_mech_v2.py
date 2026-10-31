import bpy
import sys
import os
import math

argv = sys.argv
args = argv[argv.index("--") + 1:] if "--" in argv else []
variant = args[0] if len(args) > 0 else "player"
out_dir = args[1] if len(args) > 1 else "/tmp/mech_out"
size = int(args[2]) if len(args) > 2 else 64
frames_per_dir = int(args[3]) if len(args) > 3 else 1

os.makedirs(out_dir, exist_ok=True)

# Clean scene
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
for m in list(bpy.data.materials):
    bpy.data.materials.remove(m)
for m in list(bpy.data.meshes):
    bpy.data.meshes.remove(m)

def toon_mat(name, base_color, shadow_color, highlight_color, levels=3):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes:
        nt.nodes.remove(n)
    # Shader to RGB for toon bands
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*base_color, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.6
    bsdf.inputs["Specular IOR Level"].default_value = 0.4
    shader2rgb = nt.nodes.new("ShaderNodeShaderToRGB")
    nt.links.new(bsdf.outputs["BSDF"], shader2rgb.inputs["Shader"])
    # Color ramp (constant) for bands
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = 'CONSTANT'
    # set stops
    elems = ramp.color_ramp.elements
    elems[0].position = 0.0
    elems[0].color = (*shadow_color, 1.0)
    elems[1].position = 0.45
    elems[1].color = (*base_color, 1.0)
    # add highlight stop
    e2 = elems.new(0.75)
    e2.color = (*highlight_color, 1.0)
    nt.links.new(shader2rgb.outputs["Color"], ramp.inputs["Fac"])
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(ramp.outputs["Color"], out.inputs["Surface"])
    return m

def outline_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes:
        nt.nodes.remove(n)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (0.02, 0.02, 0.03, 1.0)
    em.inputs["Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m

schemes = {
    "player": {"base": (0.95,0.78,0.12), "shadow": (0.55,0.35,0.05), "accent": (0.95,0.2,0.12), "dark": (0.12,0.1,0.08)},
    "enemy":  {"base": (0.85,0.25,0.2),  "shadow": (0.4,0.1,0.08),  "accent": (0.95,0.85,0.15), "dark": (0.1,0.05,0.05)},
    "tank":   {"base": (0.35,0.55,0.28), "shadow": (0.15,0.25,0.12), "accent": (0.85,0.75,0.2),  "dark": (0.08,0.12,0.06)},
    "drone":  {"base": (0.85,0.3,0.85),  "shadow": (0.35,0.08,0.4),  "accent": (1.0,1.0,0.25),  "dark": (0.1,0.05,0.12)},
    "boss":   {"base": (0.8,0.15,0.12),  "shadow": (0.35,0.06,0.05), "accent": (1.0,0.8,0.1),   "dark": (0.12,0.04,0.04)},
}
sc = schemes.get(variant, schemes["player"])
m_base = toon_mat("base", sc["base"], sc["shadow"], sc["accent"])
m_accent = toon_mat("accent", sc["accent"], sc["shadow"], (1,1,0.6))
m_dark = toon_mat("dark", sc["dark"], (0.02,0.02,0.02), sc["dark"])
m_outline = outline_mat("outline")

parts = []
def add_part(mesh_op, loc, scale, material, rot=(0,0,0), outline=0.025, bevel=0.0):
    mesh_op()
    obj = bpy.context.active_object
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    if obj.data.materials:
        obj.data.materials[0] = material
    else:
        obj.data.materials.append(material)
    # solidify outline
    mod = obj.modifiers.new(name="Outline", type='SOLIDIFY')
    mod.thickness = outline
    mod.offset = 1.0
    mod.use_flip_normals = True
    mod.material_offset = 1
    obj.data.materials.append(m_outline)
    if bevel > 0:
        bm = obj.modifiers.new(name="Bevel", type='BEVEL')
        bm.width = bevel
        bm.segments = 2
    parts.append(obj)
    return obj

# ---- Mecha design (stocky, 90s CGI) ----
# Torso
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,0), (1.0,0.7,1.3), m_base, bevel=0.03)
# Chest plate
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.05,0.35), (0.75,0.35,0.6), m_accent, bevel=0.02)
# Head
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,1.15), (0.45,0.4,0.4), m_accent, bevel=0.02)
# Visor
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.22,1.18), (0.3,0.08,0.12), m_dark)
# Neck
add_part(bpy.ops.mesh.primitive_cylinder_add, (0,0,0.95), (0.2,0.2,0.15), m_dark)
# Backpack / booster
add_part(bpy.ops.mesh.primitive_cube_add, (0,-0.45,0.2), (0.5,0.3,0.8), m_dark, bevel=0.02)
# Booster nozzles
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.2,-0.6,0.0), (0.12,0.12,0.25), m_accent, rot=(math.pi/2,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.2,-0.6,0.0), (0.12,0.12,0.25), m_accent, rot=(math.pi/2,0,0))
# Shoulders
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.75,0,0.55), (0.32,0.32,0.32), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.75,0,0.55), (0.32,0.32,0.32), m_accent)
# Arms (upper)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.75,0,0.15), (0.16,0.16,0.45), m_base, rot=(0,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.75,0,0.15), (0.16,0.16,0.45), m_base, rot=(0,0,0))
# Forearms
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.75,0,-0.35), (0.13,0.13,0.4), m_base, rot=(0,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.75,0,-0.35), (0.13,0.13,0.4), m_base, rot=(0,0,0))
# Hands
add_part(bpy.ops.mesh.primitive_cube_add, (-0.75,0.05,-0.6), (0.18,0.2,0.16), m_dark, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.75,0.05,-0.6), (0.18,0.2,0.16), m_dark, bevel=0.02)
# Weapon (right arm rifle)
add_part(bpy.ops.mesh.primitive_cube_add, (0.95,0.2,-0.5), (0.12,0.5,0.12), m_dark, rot=(0,math.pi/6,0), bevel=0.01)
add_part(bpy.ops.mesh.primitive_cube_add, (1.15,0.35,-0.4), (0.25,0.12,0.12), m_dark, rot=(0,math.pi/6,0), bevel=0.01)
# Legs (thigh)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.35,0,-0.95), (0.2,0.2,0.5), m_base, rot=(0,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.35,0,-0.95), (0.2,0.2,0.5), m_base, rot=(0,0,0))
# Shins
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.35,0,-1.5), (0.16,0.16,0.5), m_base, rot=(0,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.35,0,-1.5), (0.16,0.16,0.5), m_base, rot=(0,0,0))
# Knees
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.35,0,-1.25), (0.22,0.22,0.22), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.35,0,-1.25), (0.22,0.22,0.22), m_accent)
# Feet
add_part(bpy.ops.mesh.primitive_cube_add, (-0.35,0.15,-1.8), (0.28,0.45,0.18), m_dark, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.35,0.15,-1.8), (0.28,0.45,0.18), m_dark, bevel=0.02)

# World / lighting
world = bpy.data.worlds.new("World")
bpy.context.scene.world = world
world.use_nodes = True
wn = world.node_tree
for n in wn.nodes:
    wn.nodes.remove(n)
bg = wn.nodes.new("ShaderNodeBackground")
bg.inputs["Color"].default_value = (0.08,0.1,0.14,1.0)
bg.inputs["Strength"].default_value = 0.6
outw = wn.nodes.new("ShaderNodeOutputWorld")
wn.links.new(bg.outputs["Background"], outw.inputs["Surface"])
# Fog via volume (optional, keep simple)

# Lights
def add_light(type_, loc, energy, color=(1,1,1)):
    light_data = bpy.data.lights.new(name=type_, type=type_)
    light_data.energy = energy
    light_data.color = color
    obj = bpy.data.objects.new(name=type_, object_data=light_data)
    bpy.context.collection.objects.link(obj)
    obj.location = loc
    return obj

add_light('SUN', (5,5,8), 3.0, (1.0,0.95,0.85))
add_light('AREA', (-4,3,4), 80.0, (0.4,0.6,1.0))
add_light('AREA', (0,-6,2), 60.0, (1.0,0.5,0.3))

# Camera (orthographic)
cam_data = bpy.data.cameras.new("Camera")
cam_data.type = 'ORTHO'
cam_data.ortho_scale = 3.2
cam = bpy.data.objects.new("Camera", cam_data)
bpy.context.collection.objects.link(cam)
bpy.context.scene.camera = cam

# Render settings
scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.render.resolution_x = size
scene.render.resolution_y = size
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.eevee.taa_render_samples = 1
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'

# Render 8 directions
angles = [i * (math.pi/4) for i in range(8)]
for i, ang in enumerate(angles):
    cam.location = (math.cos(ang)*8, math.sin(ang)*8, 2.0)
    cam.rotation_euler = (math.radians(80), 0, ang + math.pi)
    # point camera at origin
    import mathutils
    direction = mathutils.Vector((0,0,0)) - cam.location
    cam.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    out_path = os.path.join(out_dir, f"{variant}_dir{i}.png")
    scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)
    print("RENDERED", out_path, flush=True)

print("ALL_DONE", flush=True)

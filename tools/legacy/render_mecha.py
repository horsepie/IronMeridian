import bpy
import sys
import os

argv = sys.argv
args = argv[argv.index("--") + 1:] if "--" in argv else []
variant = args[0] if len(args) > 0 else "player"
out_path = args[1] if len(args) > 1 else "/tmp/mecha.png"
frames = int(args[2]) if len(args) > 2 else 4

bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)

def toon_mat(name, color, levels=3):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes:
        nt.nodes.remove(n)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*color, 1.0)
    em.inputs["Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m

def outline_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.use_backface_culling = True
    nt = m.node_tree
    for n in nt.nodes:
        nt.nodes.remove(n)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (0.02, 0.02, 0.02, 1.0)
    em.inputs["Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m

schemes = {
    "player": ((1.0,0.85,0.1), (0.12,0.1,0.08), (0.95,0.2,0.15)),
    "enemy": ((0.95,0.3,0.2), (0.35,0.08,0.06), (1.0,0.85,0.15)),
    "tank": ((0.4,0.6,0.3), (0.15,0.25,0.12), (0.85,0.75,0.2)),
    "drone": ((0.9,0.3,0.9), (0.35,0.08,0.4), (1.0,1.0,0.25)),
    "boss": ((0.85,0.15,0.12), (0.2,0.05,0.05), (1.0,0.8,0.1)),
}
base, dark, accent = schemes.get(variant, schemes["player"])

m_base = toon_mat("base", base)
m_dark = toon_mat("dark", dark)
m_accent = toon_mat("accent", accent)
m_outline = outline_mat("outline")

parts = {}

def add_part(key, mesh_op, loc, scale, material, rot=(0,0,0), outline_thickness=0.035):
    mesh_op()
    obj = bpy.context.active_object
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    if obj.data.materials:
        obj.data.materials[0] = material
    else:
        obj.data.materials.append(material)
    # outline solidify
    mod = obj.modifiers.new(name="Outline", type='SOLIDIFY')
    mod.thickness = outline_thickness
    mod.offset = 1.0
    mod.use_flip_normals = True
    mod.material_offset = 1
    obj.data.materials.append(m_outline)
    parts[key] = obj
    return obj

# Core mecha
add_part("torso", bpy.ops.mesh.primitive_cube_add, (0,0,0), (1.0,0.65,1.25), m_base)
add_part("chest", bpy.ops.mesh.primitive_cube_add, (0,0,0.35), (0.7,0.4,0.6), m_accent)
add_part("head", bpy.ops.mesh.primitive_uv_sphere_add, (0,0,1.15), (0.4,0.4,0.4), m_accent)
add_part("visor", bpy.ops.mesh.primitive_cube_add, (0.15,0,1.15), (0.25,0.45,0.18), m_dark)
add_part("armL", bpy.ops.mesh.primitive_cylinder_add, (-1.15,0,0.35), (0.24,0.24,0.9), m_dark)
add_part("armR", bpy.ops.mesh.primitive_cylinder_add, (1.15,0,0.35), (0.24,0.24,0.9), m_dark)
add_part("gun", bpy.ops.mesh.primitive_cylinder_add, (1.7,0,0.35), (0.18,0.18,0.85), m_accent, rot=(0,1.57,0))
add_part("shoulderL", bpy.ops.mesh.primitive_cube_add, (-0.95,0,0.85), (0.35,0.5,0.25), m_accent)
add_part("shoulderR", bpy.ops.mesh.primitive_cube_add, (0.95,0,0.85), (0.35,0.5,0.25), m_accent)
add_part("legL", bpy.ops.mesh.primitive_cylinder_add, (-0.38,0,-1.1), (0.28,0.28,0.95), m_dark)
add_part("legR", bpy.ops.mesh.primitive_cylinder_add, (0.38,0,-1.1), (0.28,0.28,0.95), m_dark)
add_part("kneeL", bpy.ops.mesh.primitive_cube_add, (-0.38,0,-0.6), (0.32,0.4,0.2), m_base)
add_part("kneeR", bpy.ops.mesh.primitive_cube_add, (0.38,0,-0.6), (0.32,0.4,0.2), m_base)
add_part("footL", bpy.ops.mesh.primitive_cube_add, (-0.38,0,-1.6), (0.45,0.65,0.18), m_base)
add_part("footR", bpy.ops.mesh.primitive_cube_add, (0.38,0,-1.6), (0.45,0.65,0.18), m_base)
add_part("vent", bpy.ops.mesh.primitive_cube_add, (0,0.35,0.0), (0.35,0.15,0.5), m_dark)

# Camera
bpy.ops.object.camera_add(location=(0,-9,0))
cam = bpy.context.active_object
cam.rotation_euler = (1.5708, 0, 0)
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 4.6
bpy.context.scene.camera = cam

# Light (strong sun for toon)
bpy.ops.object.light_add(type='SUN', location=(3,-4,6))
sun = bpy.context.active_object
sun.data.energy = 4.0

scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.render.resolution_x = 96
scene.render.resolution_y = 96
scene.render.image_settings.file_format = 'PNG'
scene.render.film_transparent = True
scene.render.filter_size = 0.0

def pose(frame):
    if frame == 0:
        parts["legL"].rotation_euler = (0,0,0)
        parts["legR"].rotation_euler = (0,0,0)
        parts["armL"].rotation_euler = (0,0,0)
        parts["armR"].rotation_euler = (0,0,0)
        parts["footL"].location = (-0.38,0,-1.6)
        parts["footR"].location = (0.38,0,-1.6)
    elif frame == 1:
        parts["legL"].rotation_euler = (0.3,0,0)
        parts["legR"].rotation_euler = (-0.3,0,0)
        parts["footL"].location = (-0.38,0,-1.45)
        parts["footR"].location = (0.38,0,-1.75)
        parts["armL"].rotation_euler = (-0.25,0,0)
        parts["armR"].rotation_euler = (0.25,0,0)
    elif frame == 2:
        parts["legL"].rotation_euler = (-0.3,0,0)
        parts["legR"].rotation_euler = (0.3,0,0)
        parts["footL"].location = (-0.38,0,-1.75)
        parts["footR"].location = (0.38,0,-1.45)
        parts["armL"].rotation_euler = (0.25,0,0)
        parts["armR"].rotation_euler = (-0.25,0,0)
    elif frame == 3:
        parts["legL"].rotation_euler = (0,0,0)
        parts["legR"].rotation_euler = (0,0,0)
        parts["armR"].rotation_euler = (-0.6,0,0)
        parts["gun"].location = (1.7,0,0.6)

# Save blend
src_dir = os.path.join(os.getcwd(), "assets", "source")
os.makedirs(src_dir, exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(src_dir, variant + ".blend"))

frame_paths = []
for f in range(frames):
    pose(f)
    fp = os.path.join(os.path.dirname(out_path), f"_frame_{variant}_{f}.png")
    scene.render.filepath = fp
    bpy.ops.render.render(write_still=True)
    frame_paths.append(fp)

from PIL import Image
imgs = [Image.open(p).convert("RGBA") for p in frame_paths]
w,h = imgs[0].size
sheet = Image.new("RGBA", (w*len(imgs), h))
for i,im in enumerate(imgs):
    sheet.paste(im, (i*w, 0))
sheet.save(out_path)
print("SHEET", out_path)

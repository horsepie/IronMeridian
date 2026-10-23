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

def mat(name, color, emit=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
        bsdf.inputs["Roughness"].default_value = 1.0
        bsdf.inputs["Metallic"].default_value = 0.0
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (*color, 1.0)
            bsdf.inputs["Emission Strength"].default_value = emit
    return m

schemes = {
    "player": ((1.0,0.9,0.15), (0.15,0.1,0.1), (1.0,0.25,0.15)),
    "enemy": ((1.0,0.35,0.25), (0.45,0.1,0.08), (1.0,0.9,0.2)),
    "tank": ((0.45,0.65,0.35), (0.2,0.3,0.15), (0.9,0.75,0.2)),
    "drone": ((0.95,0.35,0.95), (0.4,0.1,0.45), (1.0,1.0,0.3)),
    "boss": ((0.95,0.2,0.15), (0.25,0.05,0.05), (1.0,0.85,0.1)),
}
base, dark, accent = schemes.get(variant, schemes["player"])

m_base = mat("base", base, 0.15)
m_dark = mat("dark", dark, 0.05)
m_accent = mat("accent", accent, 0.2)

parts = {}

def add_part(key, mesh_op, loc, scale, material, rot=(0,0,0)):
    mesh_op()
    obj = bpy.context.active_object
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    if obj.data.materials:
        obj.data.materials[0] = material
    else:
        obj.data.materials.append(material)
    parts[key] = obj
    return obj

add_part("torso", bpy.ops.mesh.primitive_cube_add, (0,0,0), (0.95,0.6,1.2), m_base)
add_part("head", bpy.ops.mesh.primitive_uv_sphere_add, (0,0,1.05), (0.42,0.42,0.42), m_accent)
add_part("armL", bpy.ops.mesh.primitive_cylinder_add, (-1.1,0,0.3), (0.22,0.22,0.85), m_dark)
add_part("armR", bpy.ops.mesh.primitive_cylinder_add, (1.1,0,0.3), (0.22,0.22,0.85), m_dark)
add_part("gun", bpy.ops.mesh.primitive_cylinder_add, (1.65,0,0.3), (0.16,0.16,0.75), m_accent, rot=(0,1.57,0))
add_part("legL", bpy.ops.mesh.primitive_cylinder_add, (-0.35,0,-1.05), (0.26,0.26,0.9), m_dark)
add_part("legR", bpy.ops.mesh.primitive_cylinder_add, (0.35,0,-1.05), (0.26,0.26,0.9), m_dark)
add_part("footL", bpy.ops.mesh.primitive_cube_add, (-0.35,0,-1.55), (0.42,0.62,0.16), m_base)
add_part("footR", bpy.ops.mesh.primitive_cube_add, (0.35,0,-1.55), (0.42,0.62,0.16), m_base)

# Camera
bpy.ops.object.camera_add(location=(0,-8,0))
cam = bpy.context.active_object
cam.rotation_euler = (1.5708, 0, 0)
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 3.2
bpy.context.scene.camera = cam

# Light (minimal, flat)
bpy.ops.object.light_add(type='SUN', location=(2,-3,5))
sun = bpy.context.active_object
sun.data.energy = 1.5

scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.render.resolution_x = 96
scene.render.resolution_y = 96
scene.render.image_settings.file_format = 'PNG'
scene.render.film_transparent = True

src_dir = os.path.join(os.getcwd(), "assets", "source")
os.makedirs(src_dir, exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(src_dir, variant + ".blend"))

def pose(frame):
    # reset
    for k in parts:
        parts[k].location = parts[k].location  # noop
    # idle
    if frame == 0:
        parts["legL"].rotation_euler = (0,0,0)
        parts["legR"].rotation_euler = (0,0,0)
        parts["armL"].rotation_euler = (0,0,0)
        parts["armR"].rotation_euler = (0,0,0)
    elif frame == 1:
        parts["legL"].rotation_euler = (0.25,0,0)
        parts["legR"].rotation_euler = (-0.25,0,0)
        parts["footL"].location = (-0.35,0,-1.45)
        parts["footR"].location = (0.35,0,-1.65)
        parts["armL"].rotation_euler = (-0.2,0,0)
        parts["armR"].rotation_euler = (0.2,0,0)
    elif frame == 2:
        parts["legL"].rotation_euler = (-0.25,0,0)
        parts["legR"].rotation_euler = (0.25,0,0)
        parts["footL"].location = (-0.35,0,-1.65)
        parts["footR"].location = (0.35,0,-1.45)
        parts["armL"].rotation_euler = (0.2,0,0)
        parts["armR"].rotation_euler = (-0.2,0,0)
    elif frame == 3:
        parts["legL"].rotation_euler = (0,0,0)
        parts["legR"].rotation_euler = (0,0,0)
        parts["armR"].rotation_euler = (0,0,0)
        parts["gun"].location = (1.75,0,0.6)

# Render frames
base_dir = os.path.dirname(out_path)
frame_paths = []
for f in range(frames):
    pose(f)
    fp = os.path.join(base_dir, f"_frame_{f}.png")
    scene.render.filepath = fp
    bpy.ops.render.render(write_still=True)
    frame_paths.append(fp)

# Assemble spritesheet with PIL
from PIL import Image
imgs = [Image.open(p).convert("RGBA") for p in frame_paths]
w,h = imgs[0].size
sheet = Image.new("RGBA", (w*len(imgs), h))
for i,im in enumerate(imgs):
    sheet.paste(im, (i*w, 0))
sheet.save(out_path)
print("SHEET", out_path)

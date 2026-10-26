import bpy, math, os, sys

argv = sys.argv
args = argv[argv.index("--") + 1:] if "--" in argv else []
variant = args[0] if len(args) > 0 else "player"
out_dir = args[1] if len(args) > 1 else "/tmp/mech_out"
size = int(args[2]) if len(args) > 2 else 64

os.makedirs(out_dir, exist_ok=True)

# Clean scene
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
for m in list(bpy.data.materials): bpy.data.materials.remove(m)
for m in list(bpy.data.meshes): bpy.data.meshes.remove(m)
for m in list(bpy.data.lights): bpy.data.lights.remove(m)
for m in list(bpy.data.cameras): bpy.data.cameras.remove(m)

world = bpy.data.worlds.new("World")
bpy.context.scene.world = world
world.use_nodes = True
wn = world.node_tree
for n in wn.nodes: wn.nodes.remove(n)
bg = wn.nodes.new("ShaderNodeBackground")
bg.inputs["Color"].default_value = (0.06,0.08,0.12,1.0)
bg.inputs["Strength"].default_value = 0.5
outw = wn.nodes.new("ShaderNodeOutputWorld")
wn.links.new(bg.outputs["Background"], outw.inputs["Surface"])

def toon_mat(name, base, shadow, highlight):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes: nt.nodes.remove(n)
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*base,1.0)
    bsdf.inputs["Roughness"].default_value = 0.55
    bsdf.inputs["Specular IOR Level"].default_value = 0.5
    s2r = nt.nodes.new("ShaderNodeShaderToRGB")
    nt.links.new(bsdf.outputs["BSDF"], s2r.inputs["Shader"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = 'CONSTANT'
    elems = ramp.color_ramp.elements
    elems[0].position = 0.0
    elems[0].color = (*shadow,1.0)
    elems[1].position = 0.42
    elems[1].color = (*base,1.0)
    e2 = elems.new(0.72)
    e2.color = (*highlight,1.0)
    nt.links.new(s2r.outputs["Color"], ramp.inputs["Fac"])
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(ramp.outputs["Color"], out.inputs["Surface"])
    return m

def outline_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes: nt.nodes.remove(n)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (0.02,0.02,0.03,1.0)
    em.inputs["Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m

sc = {"base":(0.95,0.78,0.12),"shadow":(0.5,0.32,0.05),"accent":(0.95,0.22,0.12),"dark":(0.12,0.1,0.08)}
m_base = toon_mat("base", sc["base"], sc["shadow"], sc["accent"])
m_accent = toon_mat("accent", sc["accent"], sc["shadow"], (1.0,0.85,0.2))
m_dark = toon_mat("dark", sc["dark"], (0.02,0.02,0.02), sc["dark"])
m_outline = outline_mat("outline")

def add_part(mesh_op, loc, scale, mat, rot=(0,0,0), outline=0.03, bevel=0.0):
    mesh_op()
    obj = bpy.context.active_object
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    if obj.data.materials:
        obj.data.materials[0] = mat
    else:
        obj.data.materials.append(mat)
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
    return obj

# --- Mecha ---
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,0), (1.0,0.68,1.3), m_base, bevel=0.04)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.06,0.35), (0.72,0.32,0.58), m_accent, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,1.15), (0.42,0.38,0.38), m_accent, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.22,1.18), (0.28,0.07,0.1), m_dark)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0,0,0.95), (0.18,0.18,0.14), m_dark)
add_part(bpy.ops.mesh.primitive_cube_add, (0,-0.42,0.22), (0.48,0.28,0.75), m_dark, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.18,-0.58,0.05), (0.1,0.1,0.22), m_accent, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.18,-0.58,0.05), (0.1,0.1,0.22), m_accent, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.72,0,0.52), (0.3,0.3,0.3), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.72,0,0.52), (0.3,0.3,0.3), m_accent)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.72,0,0.12), (0.15,0.15,0.42), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.72,0,0.12), (0.15,0.15,0.42), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.72,0,-0.32), (0.12,0.12,0.38), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.72,0,-0.32), (0.12,0.12,0.38), m_base)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.72,0.05,-0.55), (0.16,0.18,0.14), m_dark, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.72,0.05,-0.55), (0.16,0.18,0.14), m_dark, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.95,0.18,-0.5), (0.1,0.45,0.1), m_dark, rot=(0,0.3,0), bevel=0.01)
add_part(bpy.ops.mesh.primitive_cube_add, (1.18,0.32,-0.42), (0.22,0.1,0.1), m_dark, rot=(0,0.3,0), bevel=0.01)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.32,0,-0.9), (0.19,0.19,0.48), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.32,0,-0.9), (0.19,0.19,0.48), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.32,0,-1.45), (0.15,0.15,0.48), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.32,0,-1.45), (0.15,0.15,0.48), m_base)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.32,0,-1.2), (0.2,0.2,0.2), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.32,0,-1.2), (0.2,0.2,0.2), m_accent)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.32,0.12,-1.75), (0.26,0.4,0.16), m_dark, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.32,0.12,-1.75), (0.26,0.4,0.16), m_dark, bevel=0.02)

def add_light(type_, loc, energy, color=(1,1,1)):
    ld = bpy.data.lights.new(name=type_, type=type_)
    ld.energy = energy
    ld.color = color
    o = bpy.data.objects.new(name=type_, object_data=ld)
    bpy.context.collection.objects.link(o)
    o.location = loc
    return o
add_light('SUN', (6,4,10), 2.5, (1.0,0.95,0.85))
add_light('AREA', (-5,3,5), 120.0, (0.45,0.6,1.0))
add_light('AREA', (0,-6,3), 80.0, (1.0,0.5,0.3))

cam_data = bpy.data.cameras.new("Camera")
cam_data.type = 'ORTHO'
cam_data.ortho_scale = 3.0
cam = bpy.data.objects.new("Camera", cam_data)
bpy.context.collection.objects.link(cam)
bpy.context.scene.camera = cam

scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.render.resolution_x = size
scene.render.resolution_y = size
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.eevee.taa_render_samples = 1
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'

import mathutils
for i in range(8):
    ang = i * (math.pi/4)
    cam.location = (math.cos(ang)*8, math.sin(ang)*8, 2.0)
    d = mathutils.Vector((0,0,0)) - mathutils.Vector(cam.location)
    cam.rotation_euler = d.to_track_quat('-Z','Y').to_euler()
    scene.render.filepath = os.path.join(out_dir, f"{variant}_dir{i}.png")
    bpy.ops.render.render(write_still=True)

print("RENDERED_8_DONE")
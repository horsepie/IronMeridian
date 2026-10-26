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

# World (dark, no fog for clean alpha)
world = bpy.data.worlds.new("World")
bpy.context.scene.world = world
world.use_nodes = True
wn = world.node_tree
for n in wn.nodes: wn.nodes.remove(n)
bg = wn.nodes.new("ShaderNodeBackground")
bg.inputs["Color"].default_value = (0.05,0.07,0.12,1.0)
bg.inputs["Strength"].default_value = 0.35
outw = wn.nodes.new("ShaderNodeOutputWorld")
wn.links.new(bg.outputs["Background"], outw.inputs["Surface"])

# Simple toon material (proven to render correctly)
def toon_mat(name, base, shadow, highlight):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes: nt.nodes.remove(n)
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*base,1.0)
    bsdf.inputs["Roughness"].default_value = 0.4
    bsdf.inputs["Specular IOR Level"].default_value = 0.7
    s2r = nt.nodes.new("ShaderNodeShaderToRGB")
    nt.links.new(bsdf.outputs["BSDF"], s2r.inputs["Shader"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = 'CONSTANT'
    elems = ramp.color_ramp.elements
    elems[0].position = 0.0; elems[0].color = (*shadow,1.0)
    elems[1].position = 0.35; elems[1].color = (*base,1.0)
    e2 = elems.new(0.6); e2.color = tuple(min(1,c*1.2) for c in base)+(1.0,)
    e3 = elems.new(0.82); e3.color = (*highlight,1.0)
    nt.links.new(s2r.outputs["Color"], ramp.inputs["Fac"])
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Strength"].default_value = 1.0
    nt.links.new(ramp.outputs["Color"], em.inputs["Color"])
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m

def emission_mat(name, color, strength=3.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in nt.nodes: nt.nodes.remove(n)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*color,1.0)
    em.inputs["Strength"].default_value = strength
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return m

sc = {"base":(0.85,0.7,0.12),"shadow":(0.3,0.2,0.03),"accent":(0.9,0.2,0.1),"dark":(0.1,0.08,0.06),"metal":(0.55,0.58,0.62)}
m_base = toon_mat("base", sc["base"], sc["shadow"], sc["accent"])
m_accent = toon_mat("accent", sc["accent"], sc["shadow"], (1.0,0.6,0.2))
m_dark = toon_mat("dark", sc["dark"], (0.02,0.02,0.02), sc["dark"])
m_metal = toon_mat("metal", sc["metal"], (0.2,0.22,0.25), (0.9,0.92,0.95))
m_glow = emission_mat("glow", (1.0,0.6,0.2), 3.0)

def add_part(mesh_op, loc, scale, mat, rot=(0,0,0), bevel=0.04):
    mesh_op()
    obj = bpy.context.active_object
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    if obj.data.materials:
        obj.data.materials[0] = mat
    else:
        obj.data.materials.append(mat)
    if bevel > 0:
        bm = obj.modifiers.new(name="Bevel", type='BEVEL')
        bm.width = bevel
        bm.segments = 2
        bm.limit_method = 'ANGLE'
        bm.angle_limit = 0.5
    return obj

# --- Taller mecha (stocky, 90s CGI) ---
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,0.3), (1.1,0.7,1.5), m_base, bevel=0.05)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.08,0.6), (0.8,0.28,0.65), m_accent, bevel=0.04)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.25,0.4), (0.28,0.07,0.22), m_dark, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.25,0.22,0.5), (0.12,0.06,0.15), m_dark, bevel=0.01)
add_part(bpy.ops.mesh.primitive_cube_add, (0.25,0.22,0.5), (0.12,0.06,0.15), m_dark, bevel=0.01)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,1.4), (0.4,0.36,0.4), m_accent, bevel=0.04)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0.2,1.42), (0.28,0.06,0.1), m_dark)
add_part(bpy.ops.mesh.primitive_cube_add, (0,0,1.62), (0.35,0.12,0.08), m_accent, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.12,0,1.7), (0.025,0.025,0.2), m_metal)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0,0,1.1), (0.2,0.2,0.18), m_dark)
add_part(bpy.ops.mesh.primitive_cube_add, (0,-0.45,0.4), (0.5,0.28,0.9), m_dark, bevel=0.04)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.18,-0.62,0.15), (0.1,0.1,0.25), m_glow, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.18,-0.62,0.15), (0.1,0.1,0.25), m_glow, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_cube_add, (-0.18,-0.5,0.15), (0.16,0.14,0.2), m_metal, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.18,-0.5,0.15), (0.16,0.14,0.2), m_metal, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.8,0,0.65), (0.38,0.42,0.4), m_accent, bevel=0.06, rot=(0,0,0.15))
add_part(bpy.ops.mesh.primitive_cube_add, (0.8,0,0.65), (0.38,0.42,0.4), m_accent, bevel=0.06, rot=(0,0,-0.15))
add_part(bpy.ops.mesh.primitive_cube_add, (-0.8,0.15,0.45), (0.3,0.15,0.15), m_metal, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.8,0.15,0.45), (0.3,0.15,0.15), m_metal, bevel=0.02)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.8,0,0.1), (0.18,0.18,0.5), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.8,0,0.1), (0.18,0.18,0.5), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.8,0,-0.25), (0.14,0.14,0.18), m_metal, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.8,0,-0.25), (0.14,0.14,0.18), m_metal, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.8,0,-0.25), (0.2,0.2,0.2), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.8,0,-0.25), (0.2,0.2,0.2), m_accent)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.8,0,-0.55), (0.14,0.14,0.4), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.8,0,-0.55), (0.14,0.14,0.4), m_base)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.8,0.05,-0.8), (0.18,0.2,0.16), m_dark, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cube_add, (0.8,0.05,-0.8), (0.18,0.2,0.16), m_dark, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cube_add, (1.0,0.2,-0.7), (0.1,0.6,0.1), m_dark, rot=(0,0.3,0), bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (1.25,0.35,-0.6), (0.25,0.12,0.12), m_dark, rot=(0,0.3,0), bevel=0.02)
add_part(bpy.ops.mesh.primitive_cube_add, (0.95,0.1,-0.55), (0.12,0.12,0.08), m_accent, rot=(0,0.3,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.4,0,-1.0), (0.26,0.26,0.6), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.4,0,-1.0), (0.26,0.26,0.6), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.4,0.15,-1.4), (0.12,0.12,0.15), m_metal, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.4,0.15,-1.4), (0.12,0.12,0.15), m_metal, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.4,0,-1.4), (0.28,0.28,0.28), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.4,0,-1.4), (0.28,0.28,0.28), m_accent)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.4,0.22,-1.4), (0.3,0.12,0.22), m_accent, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cube_add, (0.4,0.22,-1.4), (0.3,0.12,0.22), m_accent, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.4,0,-1.9), (0.22,0.22,0.55), m_base)
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.4,0,-1.9), (0.22,0.22,0.55), m_base)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (-0.4,0,-2.25), (0.22,0.22,0.22), m_accent)
add_part(bpy.ops.mesh.primitive_uv_sphere_add, (0.4,0,-2.25), (0.22,0.22,0.22), m_accent)
add_part(bpy.ops.mesh.primitive_cube_add, (-0.4,0.18,-2.5), (0.32,0.48,0.2), m_dark, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cube_add, (0.4,0.18,-2.5), (0.32,0.48,0.2), m_dark, bevel=0.03)
add_part(bpy.ops.mesh.primitive_cylinder_add, (-0.4,0.3,-2.5), (0.08,0.08,0.12), m_glow, rot=(1.57,0,0))
add_part(bpy.ops.mesh.primitive_cylinder_add, (0.4,0.3,-2.5), (0.08,0.08,0.12), m_glow, rot=(1.57,0,0))

# Lighting
def add_light(type_, loc, energy, color=(1,1,1)):
    ld = bpy.data.lights.new(name=type_, type=type_)
    ld.energy = energy
    ld.color = color
    o = bpy.data.objects.new(name=type_, object_data=ld)
    bpy.context.collection.objects.link(o)
    o.location = loc
    return o
add_light('SUN', (6,4,12), 2.0, (1.0,0.95,0.85))
add_light('AREA', (-5,3,6), 120.0, (0.4,0.55,1.0))
add_light('AREA', (0,-6,4), 80.0, (1.0,0.45,0.25))
rl = add_light('AREA', (0,-8,5), 180.0, (0.9,0.95,1.0))
rl.data.size = 2.0

# Camera
cam_data = bpy.data.cameras.new("Camera")
cam_data.type = 'ORTHO'
cam_data.ortho_scale = 3.6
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
import mathutils
for i in range(8):
    ang = i*(math.pi/4)
    cam.location = (math.cos(ang)*8, math.sin(ang)*8, 2.4)
    d = mathutils.Vector((0,0,0)) - mathutils.Vector(cam.location)
    cam.rotation_euler = d.to_track_quat('-Z','Y').to_euler()
    scene.render.filepath = os.path.join(out_dir, f"{variant}_dir{i}.png")
    bpy.ops.render.render(write_still=True)

bpy.ops.wm.save_as_mainfile(filepath="/home/horsepie/Documents/Year 3/3016/SDL3GameTemplate/assets/source/mech_player_final.blend")
print("RENDERED_8_DONE")
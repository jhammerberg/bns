"""Render the built wand in obsidian: blender --background --python render.py  (or: just render)"""
import math, os
import bpy
from mathutils import Vector

BUILD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build")
S = 0.01                                        # mm -> Blender units
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def material(name, color, rough, coat):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["IOR"].default_value = 1.5
    if "Coat Weight" in b.inputs:
        b.inputs["Coat Weight"].default_value = coat
    return m


glass = material("obsidian", (0.004, 0.004, 0.006), 0.13, 0.3)
floor = material("floor", (0.22, 0.21, 0.20), 0.7, 0.0)
board = material("board", (0.02, 0.28, 0.10), 0.5, 0.0)
objs = {}
for n in ("bottom", "top", "cap", "collar", "shaft", "tip", "pin"):
    bpy.ops.wm.stl_import(filepath=os.path.join(BUILD, f"place-{n}.stl"))
    o = objs[n] = bpy.context.selected_objects[0]
    o.scale = (S, S, S)
    o.data.materials.clear()
    o.data.materials.append(glass)
bpy.ops.mesh.primitive_plane_add(size=60, location=(2, 0, -0.17))
bpy.context.object.data.materials.append(floor)


def light(loc, target, size, power, color=(1, 1, 1)):
    d = bpy.data.lights.new("area", "AREA")
    d.shape, d.size, d.size_y, d.energy, d.color = "RECTANGLE", size[0], size[1], power, color
    o = bpy.data.objects.new("area", d)
    scene.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()


light((2.0, 3.4, 2.2), (2.2, 0, 0.1), (7, 0.5), 120)                          # long strip behind: edge highlights
light((1.0, -2.2, 3.6), (2.2, 0, 0), (1.2, 2.2), 60, (0.80, 0.88, 1.0))
light((3.6, -3.0, 1.2), (3.2, 0, 0), (0.5, 1.6), 40, (0.80, 0.70, 1.0))
light((-1.5, -0.6, 1.0), (1.0, 0, 0), (0.6, 1.4), 35, (1.0, 0.93, 0.85))
light((5.6, 1.0, 1.2), (4.0, 0, 0), (0.6, 1.4), 30)
w = bpy.data.worlds.new("w")
scene.world = w
w.use_nodes = True
nt = w.node_tree
tc, grad, ramp = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeTexNoise"), nt.nodes.new("ShaderNodeValToRGB")
grad.inputs["Scale"].default_value = 2.2
ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = 0.45, 0.72
ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (0.02, 0.02, 0.03, 1), (0.75, 0.78, 0.9, 1)
nt.links.new(tc.outputs["Generated"], grad.inputs["Vector"])
nt.links.new(grad.outputs[0], ramp.inputs[0])
nt.links.new(ramp.outputs[0], nt.nodes["Background"].inputs[0])      # cloudy room: something for glass to reflect

cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
scene.render.engine = "CYCLES"
scene.cycles.samples = 96
scene.cycles.use_denoising = True
try:
    p = bpy.context.preferences.addons["cycles"].preferences
    p.compute_device_type = "METAL"
    p.get_devices()
    for d in p.devices:
        d.use = True
    scene.cycles.device = "GPU"
except Exception as e:
    print("CPU render:", e)


def shot(name, loc, target, lens, size):
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = os.path.join(BUILD, f"render-{name}.png")
    bpy.ops.render.render(write_still=True)


shot("whole", (2.05, -4.6, 2.3), (2.05, 0, 0), 38, (1700, 520))
shot("tip", (3.95, -1.5, 1.15), (3.75, 0, 0), 42, (1500, 700))
shot("thumb", (1.35, -1.25, 1.35), (1.35, 0, 0.05), 42, (1500, 700))
# matte grey: shows the real shape, which black glass hides
clay = material("clay", (0.45, 0.43, 0.40), 0.75, 0.0)
for o in objs.values():
    o.data.materials[0] = clay
shot("clay", (2.05, -4.6, 2.3), (2.05, 0, 0), 38, (1700, 520))
shot("clay-tip", (3.95, -1.5, 1.15), (3.75, 0, 0), 42, (1500, 700))
for o in objs.values():
    o.data.materials[0] = glass
for n, dx in (("cap", -0.35), ("collar", 0.45), ("pin", 0.72), ("shaft", 0.95), ("tip", 1.3)):
    objs[n].location.x += dx
objs["top"].location.y += 0.75
objs["top"].rotation_euler.x = math.pi
objs["top"].location.z -= 0.02
shot("pieces", (2.75, -5.6, 4.6), (2.75, 0.25, 0), 38, (1700, 750))

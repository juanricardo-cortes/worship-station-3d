"""Long-throw fader cap (black body with grip ridges, brushed aluminium top with a white index line) and the
fader's slot plate. Same 24-degree orthographic tilt as the knobs; transparent with a shadow catcher.

    blender -b -P art/blender/cap.py -- art/out/pedals
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector
from common import *

outdir, preview = args()
os.makedirs(outdir, exist_ok=True)
scene = reset()
IMG_W, IMG_H = 360, 300
setup_render(scene, IMG_W, IMG_H, samples=256, transparent=True)
TILT = math.radians(24.0)
bg = scene.world.node_tree.nodes["Background"]
bg.inputs[0].default_value = (0.5, 0.5, 0.52, 1)
bg.inputs[1].default_value = 0.0

W, L, H = 0.026, 0.016, 0.015   # across, along the travel, height
black = material("black", (0.008, 0.008, 0.009), rough=0.45, ior_level=0.3)
alu = material("alu", (0.85, 0.86, 0.88), rough=0.22, metal=1.0, aniso=0.7)
white = material("white", (0.9, 0.9, 0.9), rough=0.4, emission=(1, 1, 1), strength=0.3)

body = box("body", -W / 2, W / 2, -L / 2, L / 2, 0.0, H, black, bevel=0.0018, segments=4)
dip = cylinder("dip", 0, 0, -W, W, 0.020, mat=None, verts=96)
dip.rotation_euler = (0, math.radians(90), 0)
dip.location = (0, 0, H + 0.0165)
dip.hide_render = True; dip.hide_viewport = True
m = body.modifiers.new("dip", "BOOLEAN"); m.operation = "DIFFERENCE"; m.object = dip; m.solver = "EXACT"
body.modifiers.move(body.modifiers.find("dip"), 0)
# grip ridges on the front and back faces
for side in (-1, 1):
    for i in range(4):
        z = 0.003 + i * 0.0026
        r = box("ridge", -W / 2 + 0.0012, W / 2 - 0.0012, 0, 0.0008, z, z + 0.0011, black, bevel=0.0003)
        r.location = (0, side * (L / 2 + 0.0002), 0)
# aluminium insert following the dip, with the index line
insert = box("insert", -W / 2 + 0.0016, W / 2 - 0.0016, -L / 2 + 0.0016, L / 2 - 0.0016, H - 0.004, H + 0.003, alu)
m2 = insert.modifiers.new("dip", "BOOLEAN"); m2.operation = "INTERSECT"; m2.object = body; m2.solver = "EXACT"
line = box("line", -W / 2 + 0.002, W / 2 - 0.002, -0.0005, 0.0005, H - 0.004, H + 0.004, white)
m3 = line.modifiers.new("dip", "BOOLEAN"); m3.operation = "INTERSECT"; m3.object = body; m3.solver = "EXACT"
insert.location.z += 0.00015
line.location.z += 0.0003

catcher = floor(material("catch", (0.1, 0.1, 0.1)), size=1.0)
catcher.is_shadow_catcher = True
area_light("key", (-0.08, -0.06, 0.16), (0, 0, 0.005), 0.08, 1.6, (1.0, 0.97, 0.92))
area_light("rim", (0.05, 0.12, 0.08), (0, 0, 0.005), 0.08, 0.9, (1, 1, 1))
area_light("fill", (0.1, -0.08, 0.05), (0, 0, 0.005), 0.08, 0.4, (0.85, 0.9, 1.0))
area_light("sky", (0.0, 0.02, 0.2), (0, 0, 0.0), 0.25, 1.2, (1, 1, 1))

cam = camera((0, -math.sin(TILT), math.cos(TILT) + H * 0.5), (0, 0, H * 0.5), ortho_scale=0.048)
bpy.context.view_layer.update()
v0 = world_to_camera_view(scene, cam, Vector((-W / 2, 0, H)))
v1 = world_to_camera_view(scene, cam, Vector((W / 2, 0, H)))
vc = world_to_camera_view(scene, cam, Vector((0, 0, H * 0.5)))
render(scene, os.path.join(outdir, "fader_cap.png"))
with open(os.path.join(outdir, "cap_meta.txt"), "w") as f:
    f.write(f"capWidth {v1.x - v0.x:.6f}\ncapCentreY {1.0 - vc.y:.6f}\ncapAspect {IMG_H / IMG_W:.6f}\n")

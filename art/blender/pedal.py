"""Effect pedals (stompboxes) in several powder-coat colours, rendered with the same 24-degree orthographic
tilt as the knob renders so the code can put real knobs on top. Transparent background with a shadow catcher.

    blender -b -P art/blender/pedal.py -- art/out/pedals [preview]

Writes pedal_<colour>.png plus pedal_meta.txt (image-fraction positions of the knobs, LED, label and footswitch).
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
IMG_W, IMG_H = 420, 600
setup_render(scene, IMG_W, IMG_H, samples=256, preview=False, transparent=True)

W, L, H = 0.076, 0.124, 0.046           # pedal width / depth / height (metres)
TILT = math.radians(24.0)

COLOURS = {
    "black": (0.018, 0.018, 0.02), "cream": (0.78, 0.72, 0.58), "red": (0.50, 0.03, 0.03), "blue": (0.03, 0.10, 0.42),
    "teal": (0.02, 0.30, 0.30), "purple": (0.22, 0.06, 0.40), "orange": (0.80, 0.25, 0.02), "silver": (0.55, 0.56, 0.58),
    "gold": (0.70, 0.48, 0.12), "green": (0.05, 0.28, 0.08), "pink": (0.75, 0.18, 0.40), "white": (0.80, 0.80, 0.78),
}

coat = material("coat", (0.5, 0.5, 0.5), rough=0.42, coat=0.35, coat_rough=0.25)
nt = coat.node_tree
p = nt.nodes["Principled BSDF"]
noise = nt.nodes.new("ShaderNodeTexNoise"); noise.inputs["Scale"].default_value = 900.0
bump = nt.nodes.new("ShaderNodeBump"); bump.inputs["Strength"].default_value = 0.08
nt.links.new(noise.outputs["Fac"], bump.inputs["Height"]); nt.links.new(bump.outputs["Normal"], p.inputs["Normal"])
chrome = material("chrome", (0.9, 0.9, 0.92), rough=0.08, metal=1.0)
satin = material("satin", (0.8, 0.8, 0.82), rough=0.3, metal=1.0)
dark = material("dark", (0.01, 0.01, 0.01), rough=0.5)
rubber = material("rubber", (0.02, 0.02, 0.02), rough=0.8)

body = box("body", -W / 2, W / 2, -L / 2, L / 2, 0.003, H, coat, bevel=0.007, segments=6)
for fx in (-W / 2 + 0.008, W / 2 - 0.008):
    for fy in (-L / 2 + 0.01, L / 2 - 0.01):
        cylinder("foot", fx, fy, 0.0, 0.004, 0.005, mat=rubber)
# footswitch: hex nut, threaded collar, chrome button
FS = (0.0, -0.041)
hexnut = cylinder("nut", FS[0], FS[1], H, H + 0.004, 0.0105, mat=satin, verts=6)
cylinder("collar", FS[0], FS[1], H + 0.004, H + 0.012, 0.0075, mat=satin, verts=40)
cylinder("button", FS[0], FS[1], H + 0.012, H + 0.017, 0.0068, 0.0062, chrome, 48)
# LED bezel (the LED itself is drawn in code)
LED = (0.0, 0.0535)
cylinder("ledbezel", LED[0], LED[1], H, H + 0.0018, 0.0034, mat=chrome, verts=32)
cylinder("led", LED[0], LED[1], H + 0.0018, H + 0.0022, 0.0022, mat=dark, verts=32)
# side jacks
for side in (-1, 1):
    j = cylinder("jack", 0, 0, 0, 0.004, 0.0062, mat=satin, verts=6)
    j.rotation_euler = (0, math.radians(90), 0)
    j.location = (side * (W / 2 + 0.002), 0.03, H * 0.62)
# top plate edge: a thin recessed line to separate the graphics area
catcher = floor(material("catch", (0.1, 0.1, 0.1)), size=2.0)
catcher.is_shadow_catcher = True

area_light("key", (-0.25, -0.15, 0.45), (0, 0, 0.02), 0.25, 2.6, (1.0, 0.97, 0.92))
area_light("fill", (0.3, -0.25, 0.2), (0, 0, 0.02), 0.3, 0.5, (0.85, 0.9, 1.0))
area_light("rim", (0.1, 0.35, 0.25), (0, 0, 0.02), 0.25, 1.4, (1, 1, 1))
area_light("top", (0.0, 0.0, 0.5), (0, 0, 0.0), 0.3, 0.6, (1, 1, 1))

D = 1.0
cam = camera((0, -D * math.sin(TILT), D * math.cos(TILT) + H * 0.5), (0, 0, H * 0.5), ortho_scale=0.168)
bpy.context.view_layer.update()


def frac(x, y, z):
    v = world_to_camera_view(scene, cam, Vector((x, y, z)))
    return v.x, 1.0 - v.y          # image fractions, y down


meta = {}
meta["fsX"], meta["fsY"] = frac(FS[0], FS[1], H + 0.017)
meta["fsR"] = 0.0105 / 0.168 * IMG_H / IMG_W            # footswitch radius as a fraction of the width
meta["ledX"], meta["ledY"] = frac(LED[0], LED[1], H + 0.002)
meta["labelX"], meta["labelY"] = frac(0.0, -0.013, H)
for n, xs, y in [(2, (-0.0175, 0.0175), 0.030), (3, (-0.0235, 0.0, 0.0235), 0.030)]:
    for i, x in enumerate(xs):
        meta[f"k{n}_{i}X"], meta[f"k{n}_{i}Y"] = frac(x, y, H)
meta["k1_0X"], meta["k1_0Y"] = frac(0.0, 0.030, H)
meta["knob1Size"] = 0.036 / 0.168 * IMG_H / IMG_W
meta["knob2Size"] = 0.030 / 0.168 * IMG_H / IMG_W       # knob box size as a fraction of the width
meta["knob3Size"] = 0.025 / 0.168 * IMG_H / IMG_W
x0, y0 = frac(-W / 2, L / 2, H); x1, y1 = frac(W / 2, -L / 2, H)
meta["topL"], meta["topT"], meta["topR"], meta["topB"] = x0, y0, x1, y1
meta["aspect"] = IMG_H / IMG_W

names = list(COLOURS)[:2] if preview else list(COLOURS)
for name in names:
    p.inputs["Base Color"].default_value = (*COLOURS[name], 1)
    render(scene, os.path.join(outdir, f"pedal_{name}.png"))

with open(os.path.join(outdir, "pedal_meta.txt"), "w") as f:
    for k, v in meta.items():
        f.write(f"{k} {v:.6f}\n")
print("META", meta)

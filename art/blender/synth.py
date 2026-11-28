"""Flagship synthesizer on a dark stage (the hero image of the Synth pack).

    blender -b -P art/blender/synth.py -- art/out/hero_synth.png [preview]
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from common import *

out, preview = args()
scene = reset()
setup_render(scene, 1800, 760, samples=384, preview=preview)

alu = material("alu", (0.10, 0.105, 0.115), rough=0.32, metal=1.0, aniso=0.6)
panel = material("panel", (0.025, 0.027, 0.03), rough=0.38, coat=0.3, coat_rough=0.2)
walnut = material("walnut", (0.07, 0.03, 0.014), rough=0.5, coat=0.25, coat_rough=0.2)
ivory = material("ivory", (0.88, 0.88, 0.86), rough=0.25, coat=0.3)
ebony = material("ebony", (0.012, 0.012, 0.013), rough=0.3, coat=0.5)
knobm = material("knob", (0.02, 0.02, 0.022), rough=0.4)
knobcap = material("knobcap", (0.75, 0.76, 0.78), rough=0.22, metal=1.0)
rubber = material("rubber", (0.03, 0.03, 0.03), rough=0.7)
screen = material("screen", (0.0, 0.0, 0.0), rough=0.05, emission=(0.15, 0.75, 1.0), strength=1.6)
led_cyan = material("ledc", (0.0, 0.0, 0.0), emission=(0.2, 0.85, 1.0), strength=18.0)
led_violet = material("ledv", (0.0, 0.0, 0.0), emission=(0.6, 0.35, 1.0), strength=18.0)
led_pink = material("ledp", (0.0, 0.0, 0.0), emission=(1.0, 0.3, 0.7), strength=14.0)
stage = material("stage", (0.006, 0.006, 0.007), rough=0.22, ior_level=0.25)

L, D = 1.12, 0.40        # body length / depth
Z0, Z1 = 0.0, 0.085      # body bottom / top

box("body", 0.0, L, 0.155, D, Z0 + 0.012, Z1, alu, bevel=0.01)
box("base", 0.0, L, -0.005, 0.16, Z0 + 0.012, Z1 - 0.034, alu, bevel=0.006)
box("panel", 0.02, L - 0.02, 0.17, D - 0.015, Z1 - 0.004, Z1 + 0.012, panel, bevel=0.006)
box("cheekL", -0.035, 0.0, -0.01, D + 0.01, Z0, Z1 + 0.035, walnut, bevel=0.012)
box("cheekR", L, L + 0.035, -0.01, D + 0.01, Z0, Z1 + 0.035, walnut, bevel=0.012)
box("keybed", 0.115, L - 0.015, 0.0, 0.16, Z1 - 0.034, Z1 - 0.031, panel)

# 61 keys from C: 36 white, 25 black
keyw = (L - 0.14) / 36.0
pattern = "CDEFGAB"
for i in range(36):
    x0 = 0.12 + i * keyw
    box(f"w{i}", x0 + 0.0005, x0 + keyw - 0.0005, 0.0, 0.15, Z1 - 0.03, Z1 - 0.012, ivory, bevel=0.0012)
    if pattern[i % 7] in "CDFGA" and i < 35:
        cx = x0 + keyw
        box(f"b{i}", cx - 0.0055, cx + 0.0055, 0.06, 0.15, Z1 - 0.012, Z1 - 0.002, ebony, bevel=0.001)

# pitch / mod wheels
for i, x in enumerate((0.035, 0.075)):
    w = cylinder(f"wheel{i}", 0, 0, -0.009, 0.009, 0.022, mat=rubber, verts=40)
    w.rotation_euler = (0, math.radians(90), 0)
    w.location = (x, 0.08, Z1 - 0.022)
    box(f"wheelwell{i}", x - 0.013, x + 0.013, 0.03, 0.13, Z1 - 0.034, Z1 - 0.030, ebony)

# screen in the middle, knob rows either side, a row of lit buttons
box("bezel", 0.43, 0.69, 0.235, 0.36, Z1 + 0.012, Z1 + 0.016, ebony, bevel=0.002)
box("screen", 0.44, 0.68, 0.245, 0.35, Z1 + 0.016, Z1 + 0.0165, screen)
for row, y in enumerate((0.32, 0.25)):
    for i in range(6):
        for side, x0 in ((0, 0.10), (1, 0.74)):
            x = x0 + i * 0.05
            r = 0.014 if row == 0 else 0.011
            cylinder("knob", x, y, Z1 + 0.012, Z1 + 0.034, r, r * 0.92, knobm, 40)
            cylinder("cap", x, y, Z1 + 0.034, Z1 + 0.036, r * 0.75, r * 0.75, knobcap, 40)
            # light ring around the knob
            ring = cylinder("ring", x, y, Z1 + 0.012, Z1 + 0.0125, r + 0.006, r + 0.006, [led_cyan, led_violet, led_pink][(i + side) % 3], 40)
for i in range(16):
    x = 0.10 + i * 0.058
    box(f"btn{i}", x, x + 0.03, 0.19, 0.21, Z1 + 0.012, Z1 + 0.02, ebony, bevel=0.002)
    if i % 3 != 2:
        box(f"btnled{i}", x + 0.008, x + 0.022, 0.2045, 0.2085, Z1 + 0.0201, Z1 + 0.0204, led_cyan if i % 2 else led_violet)
# light strip along the front edge
box("strip", 0.12, L - 0.02, -0.006, -0.002, Z1 - 0.032, Z1 - 0.028, led_cyan)

floor(stage)

area_light("key", (0.5, -1.4, 1.8), (0.56, 0.2, 0.05), 1.6, 120, (0.95, 0.95, 1.0))
area_light("rimL", (-0.9, 1.4, 1.3), (0.56, 0.2, 0.05), 1.0, 110, (0.55, 0.35, 1.0))
area_light("rimR", (2.0, 1.4, 1.3), (0.56, 0.2, 0.05), 1.0, 110, (0.2, 0.8, 1.0))
area_light("top", (0.56, 0.4, 2.6), (0.56, 0.2, 0.0), 1.2, 60, (1.0, 1.0, 1.0))
spot_light("pool", (0.56, 0.1, 3.5), (0.56, 0.2, 0.0), 500, 32, 0.9, (0.85, 0.9, 1.0), 0.5)

camera((1.62, -1.30, 0.80), (0.56, 0.20, 0.05), lens=40, shift_y=0.0)
render(scene, out)

# The STAGE backdrop: the same stage without the synth, with haze and coloured beams. The code draws the synth's
# live waveform in the middle of it.  -> hero_synth_stage.png
for o in list(scene.objects):
    if o.type in ("MESH", "CURVE") and o.name != "floor":
        bpy.data.objects.remove(o, do_unlink=True)
haze = box("haze", -6, 7, -4, 8, 0.0, 5.0)
hm = bpy.data.materials.new("haze"); hm.use_nodes = True
nt = hm.node_tree; nt.nodes.remove(nt.nodes["Principled BSDF"])
vol = nt.nodes.new("ShaderNodeVolumePrincipled"); vol.inputs["Density"].default_value = 0.06
nt.links.new(vol.outputs[0], nt.nodes["Material Output"].inputs["Volume"])
assign(haze, hm)
for o in scene.objects:
    if o.type == "LIGHT":
        o.visible_volume_scatter = False     # only the beams light the haze
        o.visible_camera = False
        o.visible_glossy = o.data.type == "SPOT"   # no softbox squares mirrored in the floor
for x, colour in ((-0.8, (0.55, 0.35, 1.0)), (0.2, (0.2, 0.8, 1.0)), (1.2, (0.55, 0.35, 1.0)), (2.1, (0.2, 0.8, 1.0))):
    spot_light("beam", (x, 2.6, 2.8), (0.56 + (x - 0.56) * 0.3, 0.1, 0.0), 700, 10, 0.35, colour, 0.02)
scene.cycles.volume_bounces = 1
render(scene, out.replace(".png", "_stage.png"))

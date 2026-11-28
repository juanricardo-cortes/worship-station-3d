"""Orchestra stage before the concert: chairs and lit music stands in arcs, timpani, a conductor's podium,
warm spotlights through a little haze (the hero image of the Orchestra pack).

    blender -b -P art/blender/orchestra.py -- art/out/hero_orchestra.png [preview]
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from common import *

out, preview = args()
scene = reset()
setup_render(scene, 1800, 760, samples=512, preview=preview)


def wood_material(name, dark, light, scale=6.0, rough=0.35, coat=0.3):
    m = material(name, dark, rough=rough, coat=coat, coat_rough=0.15)
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    tex = nt.nodes.new("ShaderNodeTexWave")
    tex.inputs["Scale"].default_value = scale
    tex.inputs["Distortion"].default_value = 6.0
    tex.inputs["Detail"].default_value = 4.0
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (*dark, 1)
    ramp.color_ramp.elements[1].color = (*light, 1)
    nt.links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], p.inputs["Base Color"])
    return m


stage_wood = wood_material("stagewood", (0.10, 0.05, 0.022), (0.22, 0.12, 0.055), scale=3.0, rough=0.3, coat=0.5)
wall_wood = wood_material("wallwood", (0.06, 0.03, 0.014), (0.14, 0.075, 0.035), scale=2.0, rough=0.5, coat=0.1)
black = material("black", (0.012, 0.012, 0.013), rough=0.45)
chrome = material("chrome", (0.8, 0.8, 0.82), rough=0.15, metal=1.0)
copper = material("copper", (0.85, 0.48, 0.28), rough=0.18, metal=1.0)
head = material("head", (0.85, 0.82, 0.74), rough=0.5)
paper = material("paper", (0.85, 0.83, 0.78), rough=0.8)
lamp = material("lamp", (0.0, 0.0, 0.0), emission=(1.0, 0.72, 0.42), strength=7.0)
gold = material("gold", (0.9, 0.7, 0.35), rough=0.25, metal=1.0)

# stage floor and the acoustic wall behind
floor(stage_wood, size=30.0)
for i in range(-26, 27):
    a = math.radians(i * 3.2)
    r = 6.4
    x, y = r * math.sin(a), r * math.cos(a) - 1.0
    slat = box(f"slat{i}", -0.16, 0.16, -0.08, 0.08, 0.0, 4.5, wall_wood, bevel=0.01)
    slat.location = (x, y, 0)
    slat.rotation_euler = (0, 0, -a)


def chair(x, y, facing):
    g = []
    g.append(box("seat", -0.21, 0.21, -0.2, 0.2, 0.44, 0.48, black, bevel=0.01))
    g.append(box("back", -0.2, 0.2, 0.17, 0.2, 0.55, 0.85, black, bevel=0.012))
    for lx in (-0.18, 0.18):
        for ly in (-0.17, 0.17):
            g.append(rod("leg", (lx, ly, 0.0), (lx, ly, 0.44), 0.011, chrome, 10))
    g.append(rod("post", (-0.16, 0.18, 0.44), (-0.16, 0.18, 0.62), 0.01, chrome, 10))
    g.append(rod("post", (0.16, 0.18, 0.44), (0.16, 0.18, 0.62), 0.01, chrome, 10))
    for o in g:
        o.location = o.location.copy() if o.rotation_mode == "QUATERNION" else o.location
        o.select_set(False)
    place(g, x, y, facing)


def place(objs, x, y, facing):
    pivot = bpy.data.objects.new("pivot", None)
    link(pivot)
    for o in objs:
        o.parent = pivot
    pivot.location = (x, y, 0)
    pivot.rotation_euler = (0, 0, facing)


def stand(x, y, facing, lit=True):
    g = [rod("stem", (0, 0, 0.02), (0, 0, 1.0), 0.012, black, 12)]
    for a in range(3):
        aa = a * 2.094
        g.append(rod("foot", (0, 0, 0.02), (0.22 * math.cos(aa), 0.22 * math.sin(aa), 0.0), 0.008, black, 8))
    desk = box("desk", -0.25, 0.25, -0.008, 0.008, 0.0, 0.34, black, bevel=0.004)
    desk.location = (0, 0.02, 0.98)
    desk.rotation_euler = (math.radians(-22), 0, 0)
    g.append(desk)
    sheet = box("sheet", -0.21, 0.21, -0.0015, 0.0015, 0.0, 0.28, paper)
    sheet.location = (0, 0.005, 1.01)
    sheet.rotation_euler = (math.radians(-22), 0, 0)
    g.append(sheet)
    if lit:
        l = box("lamp", -0.09, 0.09, -0.015, 0.015, -0.01, 0.01, lamp)
        l.location = (0, -0.06, 1.33)
        g.append(l)
        g.append(rod("lamparm", (0, 0.06, 1.30), (0, -0.04, 1.34), 0.005, chrome, 8))
    place(g, x, y, facing)


# three arcs of players around the conductor (who stands at y = -0.6), each pair sharing a stand
for row, (r, n) in enumerate([(2.0, 7), (3.0, 10), (4.0, 13)]):
    span = math.radians(120 - row * 10)
    for i in range(n):
        a = -span / 2 + span * i / (n - 1)
        x, y = r * math.sin(a), r * math.cos(a) - 0.6
        chair(x, y, -a)
        if i % 2 == 0:
            sx, sy = (r - 0.55) * math.sin(a), (r - 0.55) * math.cos(a) - 0.6
            stand(sx, sy, -a + math.pi, lit=(row + i) % 3 != 1)

# timpani at the back, on a riser
riser = box("riser", -2.2, 2.2, 3.6, 5.2, 0.0, 0.35, stage_wood, bevel=0.01)
for i, (tx, tr) in enumerate([(-1.2, 0.36), (-0.35, 0.40), (0.55, 0.34), (1.35, 0.30)]):
    ty = 4.45
    bowl = cylinder(f"bowl{i}", tx, ty, 0.35 + 0.45, 0.35 + 0.82, tr * 0.55, tr, copper, 64)
    cylinder(f"head{i}", tx, ty, 0.35 + 0.82, 0.35 + 0.84, tr + 0.012, tr + 0.012, head, 64)
    cylinder(f"hoop{i}", tx, ty, 0.35 + 0.80, 0.35 + 0.835, tr + 0.02, tr + 0.02, chrome, 64)
    for k in range(3):
        a = k * 2.094 + 0.5
        rod("tleg", (tx + tr * 0.45 * math.cos(a), ty + tr * 0.45 * math.sin(a), 0.36),
            (tx + tr * 0.7 * math.cos(a), ty + tr * 0.7 * math.sin(a), 0.82), 0.012, chrome, 8)

# conductor's podium with a brass rail
box("podium", -0.45, 0.45, -1.05, -0.25, 0.0, 0.22, black, bevel=0.02)
rod("rail1", (-0.4, -0.3, 0.22), (-0.4, -0.3, 1.0), 0.012, gold, 12)
rod("rail2", (0.4, -0.3, 0.22), (0.4, -0.3, 1.0), 0.012, gold, 12)
rod("rail3", (-0.4, -0.3, 1.0), (0.4, -0.3, 1.0), 0.012, gold, 12)
stand(0.0, -0.45, math.pi, lit=True)

# a little haze so the spotlights show
haze = box("haze", -12, 12, -10, 12, 0.0, 8.0)
hm = bpy.data.materials.new("haze")
hm.use_nodes = True
nt = hm.node_tree
nt.nodes.remove(nt.nodes["Principled BSDF"])
vol = nt.nodes.new("ShaderNodeVolumePrincipled")
vol.inputs["Density"].default_value = 0.012
nt.links.new(vol.outputs[0], nt.nodes["Material Output"].inputs["Volume"])
assign(haze, hm)

for x, y in [(-2.4, 1.6), (0.0, 2.2), (2.4, 1.6), (0.0, 4.4), (-1.3, 0.6), (1.3, 0.6)]:
    spot_light("spot", (x * 0.8, y - 1.5, 7.5), (x, y, 0.0), 5500, 26, 0.7, (1.0, 0.82, 0.6), 0.3)
area_light("front", (0.0, -7.0, 4.0), (0.0, 1.5, 0.8), 4.0, 300, (1.0, 0.9, 0.8))
area_light("back", (0.0, 7.0, 5.0), (0.0, 2.0, 0.5), 6.0, 200, (0.6, 0.7, 1.0))

camera((0.0, -7.6, 3.1), (0.0, 1.6, 0.6), lens=34, shift_y=0.0)
render(scene, out)

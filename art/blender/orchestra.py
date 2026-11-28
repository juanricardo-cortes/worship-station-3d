"""Orchestra stage before the concert: chairs and lit music stands in arcs, timpani, a conductor's podium,
warm spotlights through a little haze (the hero image of the Orchestra pack).

    blender -b -P art/blender/orchestra.py -- art/out/hero_orchestra.png [preview]

The instruments are on stage and play themselves: after the hero image (everything at rest), each section is lit by
its own spot and rendered through a few frames of playing, cropped to the section: hero_orchestra_<section>_<n>.png,
plus hero_orchestra_sections.txt (per section: crop rectangle as image fractions, frame count, loop / strike).
The code fades a section's frames in while that section is sounding.
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector, Matrix
from common import *
from orch_instruments import *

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
    spot_light("spot", (x * 0.8, y - 1.5, 7.5), (x, y, 0.0), 3800, 26, 0.7, (1.0, 0.82, 0.6), 0.3)
area_light("front", (0.0, -7.0, 4.0), (0.0, 1.5, 0.8), 4.0, 300, (1.0, 0.9, 0.8))
area_light("back", (0.0, 7.0, 5.0), (0.0, 2.0, 0.5), 6.0, 200, (0.6, 0.7, 1.0))

import orch_instruments
orch_instruments.init()
from orch_instruments import *

# --- the instruments ------------------------------------------------------------------------------------------------
def seat(row, i):
    r, n = [(2.0, 7), (3.0, 10), (4.0, 13)][row]
    span = math.radians(120 - row * 10)
    a = -span / 2 + span * i / (n - 1)
    return r, a


def in_front(row, i, d):
    r, a = seat(row, i)
    return (r - d) * math.sin(a), (r - d) * math.cos(a) - 0.6, -a


sections = {}   # name -> dict(objs=[roots], pose=fn(frame or None for rest), kind)
F = 6

# strings: violins resting on the front-left seats, cellos on the right with their bows
for row, i in [(0, 0), (0, 1), (0, 2), (1, 0), (1, 1), (1, 2), (1, 3)]:
    r, a = seat(row, i)
    violin_on_seat(r * math.sin(a), r * math.cos(a) - 0.6, -a)
cellos = []
for row, i in [(0, 4), (0, 5), (0, 6), (1, 6), (1, 7), (1, 8), (1, 9)]:
    x, y, f = in_front(row, i, 0.32)
    cellos.append(bowed(x, y, f, 1.0, lean=16.0))


def pose_bows(players, frame, amp):
    for k, (g, bow, rest) in enumerate(players):
        d = amp * math.sin(2 * math.pi * frame / F + k * 1.7) if frame is not None else 0.0
        bow.matrix_basis = rest @ Matrix.Translation((d, 0, 0))


sections["strings"] = dict(objs=[c[0] for c in cellos], pose=lambda f: pose_bows(cellos, f, 0.17), kind="loop")

# low end: three double basses standing at the back right
basses = []
for i in (10, 11, 12):
    x, y, f = in_front(2, i, 0.45)
    basses.append(bowed(x, y, f, 1.45, lean=10.0, body=BASSWOOD))
sections["low"] = dict(objs=[b[0] for b in basses], pose=lambda f: pose_bows(basses, f, 0.15), kind="loop")

# brass: trumpets back centre-left, trombones back centre-right, held up as if played
brass = []
for i in (4, 5, 6):
    x, y, f = in_front(2, i, 0.35)
    brass.append(("tpt", trumpet(x, y, 1.42, f), None))
for i in (7, 8, 9):
    x, y, f = in_front(2, i, 0.3)
    g, slide = trombone(x, y, 1.45, f)
    brass.append(("tbn", g, slide))
bpy.context.view_layer.update()
brass_rest = [b[1].matrix_basis.copy() for b in brass]


def pose_brass(frame):
    for k, (kind, g, slide) in enumerate(brass):
        rest = brass_rest[k]
        if frame is None:
            g.matrix_basis = rest
            if slide: slide.matrix_basis = Matrix.Identity(4)
            continue
        ph = 2 * math.pi * frame / F + k * 1.3
        g.matrix_basis = Matrix.Translation((0, 0, 0.012 * math.sin(ph))) @ rest @ Matrix.Rotation(math.radians(2.5 * math.sin(ph)), 4, "Y")
        if slide: slide.matrix_basis = Matrix.Translation((0.17 * (1 + math.sin(ph)), 0, 0))


sections["brass"] = dict(objs=[b[1] for b in brass], pose=pose_brass, kind="loop")

# timpani: a pair of mallets over the two middle drums
HEAD_Z = 0.35 + 0.845
mallets = []
for tx, side in ((-0.35, 1), (0.55, -1)):
    mallets.append((mallet(), Vector((tx + side * 0.08, 4.45 - 0.05, HEAD_Z))))
STRIKE = [0.26, 0.12, 0.0, 0.07, 0.16, 0.26]


def pose_mallets(frame):
    for k, (m, at) in enumerate(mallets):
        lift = 0.26 if frame is None else STRIKE[(frame + k * 3) % F]
        d = Vector((0.0, -0.8, -0.45)).normalized()
        ball = at + Vector((0, 0, 0.022 + lift))
        rot = Vector((1, 0, 0)).rotation_difference(d).to_matrix().to_4x4()
        m.matrix_basis = Matrix.Translation(ball - d * 0.36) @ rot


sections["timpani"] = dict(objs=[m for m, _ in mallets], pose=pose_mallets, kind="strike")

# hits: a suspended cymbal and a concert bass drum with its mallet, on the riser ends
cym = cymbal_on_stand(1.95, 4.2, 0.35)
cym_rest = cym.matrix_basis.copy()
drum_c = bass_drum(-1.9, 4.25, 0.35)
beater = mallet(FELT, 0.42, 0.035)
normal = Matrix.Rotation(math.radians(25), 3, "Z") @ Vector((1, 0, 0))
WOBBLE = [9.0, -7.0, 5.0, -3.5, 2.0, -1.0]
BEAT = [0.0, 0.06, 0.14, 0.2, 0.24, 0.26]


def pose_hits(frame):
    cym.matrix_basis = cym_rest @ Matrix.Rotation(math.radians(0.0 if frame is None else WOBBLE[frame]), 4, "X")
    gap = 0.26 if frame is None else BEAT[frame]
    ball = drum_c + normal * (0.27 + gap) + Vector((0, 0, 0.05))
    d = (-normal + Vector((0, 0, -0.35))).normalized()
    rot = Vector((1, 0, 0)).rotation_difference(d).to_matrix().to_4x4()
    beater.matrix_basis = Matrix.Translation(ball - d * 0.42) @ rot


sections["hits"] = dict(objs=[cym, beater], pose=pose_hits, kind="strike")
for sec in sections.values():
    sec["pose"](None)

cam = camera((0.0, -7.6, 3.1), (0.0, 1.6, 0.6), lens=34, shift_y=0.0)
bpy.context.view_layer.update()


def meshes(roots):
    seen = []
    for r_ in roots:
        for o in [r_] + list(r_.children_recursive):
            if o.type in ("MESH", "CURVE") and o not in seen:
                seen.append(o)
    return seen


# one spot per section, off for the hero image
for name, sec in sections.items():
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ Vector(c) for o in meshes(sec["objs"]) for c in o.bound_box]
    centre = sum(pts, Vector()) / len(pts)
    spread = max((p_ - centre).length for p_ in pts)
    l_ = spot_light("sec_" + name, (centre.x * 0.7, centre.y - 2.5, 6.5), (centre.x, centre.y, centre.z * 0.5), 15000,
                    min(40.0, max(14.0, math.degrees(math.atan(spread * 1.3 / 7.0)) * 2.0)), 0.6, (1.0, 0.86, 0.66), 0.25)
    l_.visible_volume_scatter = False
    l_.hide_render = True
    sec["light"] = l_

render(scene, out)

W_, H_ = scene.render.resolution_x * scene.render.resolution_percentage // 100, scene.render.resolution_y * scene.render.resolution_percentage // 100
meta = []
for name, sec in sections.items():
    # crop: everything the section's instruments cover over all frames, plus a margin for their light
    xs, ys = [], []
    for f in range(F):
        sec["pose"](f)
        bpy.context.view_layer.update()
        for o in meshes(sec["objs"]):
            for c in o.bound_box:
                v = world_to_camera_view(scene, cam, o.matrix_world @ Vector(c))
                xs.append(v.x); ys.append(1.0 - v.y)
    m_ = 0.045
    l0 = max(0.0, math.floor((min(xs) - m_) * W_) / W_); r0 = min(1.0, math.ceil((max(xs) + m_) * W_) / W_)
    t0 = max(0.0, math.floor((min(ys) - m_ * 2.4) * H_) / H_); b0 = min(1.0, math.ceil((max(ys) + m_ * 2.4) * H_) / H_)
    scene.render.use_border = True
    scene.render.use_crop_to_border = True
    scene.render.border_min_x, scene.render.border_max_x = l0, r0
    scene.render.border_min_y, scene.render.border_max_y = 1.0 - b0, 1.0 - t0
    sec["light"].hide_render = False
    for f in range(F):
        sec["pose"](f)
        render(scene, out.replace(".png", "_" + name + "_" + str(f) + ".png"))
    sec["light"].hide_render = True
    sec["pose"](None)
    meta.append(" ".join([name, f"{l0:.6f}", f"{t0:.6f}", f"{r0:.6f}", f"{b0:.6f}", str(F), sec["kind"]]))
scene.render.use_border = False
with open(out.replace(".png", "_sections.txt"), "w") as fh:
    fh.write("\n".join(meta) + "\n")


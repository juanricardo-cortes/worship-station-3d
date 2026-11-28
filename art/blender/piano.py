"""Concert grand piano on a dark stage (the hero image of the Keys pack).

    blender -b -P art/blender/piano.py -- art/out/hero_piano.png [preview]

Also renders the same shot with every white key pressed (hero_piano_wdown.png) and every black key pressed
(hero_piano_bdown.png), dampers lifted for the pressed keys, and writes hero_piano_keys.txt: per key (A0..C8) the
outline of the key and of its damper in the image (convex hulls of the up and down positions, as image fractions).
The code swaps in a pressed key's pixels when that note plays.
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector, Matrix
from common import *

out, preview = args()
scene = reset()
setup_render(scene, 1800, 760, samples=384, preview=preview)

lacquer = material("lacquer", (0.006, 0.006, 0.007), rough=0.12, coat=1.0, coat_rough=0.015)
lacquer_in = material("lacquer_in", (0.01, 0.01, 0.011), rough=0.35)
ivory = material("ivory", (0.86, 0.84, 0.79), rough=0.22, coat=0.4, coat_rough=0.05)
ebony = material("ebony", (0.012, 0.012, 0.013), rough=0.28, coat=0.5, coat_rough=0.08)
brass = material("brass", (0.92, 0.72, 0.38), rough=0.18, metal=1.0)
plate = material("plate", (0.78, 0.60, 0.30), rough=0.32, metal=1.0)
steel = material("steel", (0.85, 0.85, 0.86), rough=0.18, metal=1.0)
copper = material("copper", (0.80, 0.45, 0.25), rough=0.25, metal=1.0)
spruce = material("spruce", (0.62, 0.44, 0.24), rough=0.45)
felt = material("felt", (0.02, 0.02, 0.02), rough=0.9)
redfelt = material("redfelt", (0.30, 0.02, 0.03), rough=0.9)
stage = material("stage", (0.012, 0.012, 0.014), rough=0.32, coat=0.6, coat_rough=0.12)

W = 1.48                 # case width
Z0, Z1 = 0.62, 0.93      # rim bottom / top

# Grand outline (CCW): keyboard side at y = 0, straight bass side on the left, the S-shaped bentside on the right.
right_side = [(W, 0.0), (W, 0.40), (1.455, 0.62), (1.36, 0.84), (1.19, 1.06), (1.00, 1.26), (0.84, 1.46), (0.72, 1.64),
              (0.63, 1.80), (0.52, 1.92), (0.38, 1.99), (0.22, 2.02), (0.09, 1.99), (0.0, 1.92)]
outline = [(0.0, 0.0)] + catmull(right_side, per=10) + [(0.0, 0.0)]
outline = outline[:-1]
# drop near-duplicate points
clean = [outline[0]]
for p in outline[1:]:
    if (Vector(p) - Vector(clean[-1])).length > 0.004:
        clean.append(p)
outline = clean
inner = offset_outline(outline, 0.04)


def boundary_y(x, pts):
    """Largest y of the outline at a given x (the far end of the strings)."""
    best = 0.0
    n = len(pts)
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        if (x0 - x) * (x1 - x) <= 0 and x0 != x1:
            t = (x - x0) / (x1 - x0)
            best = max(best, y0 + t * (y1 - y0))
    return best


# rim: the outer shell minus the inside
rim = prism("rim", outline, Z0, Z1, lacquer, bevel=0.006)
cut = prism("rim_cut", inner, Z0 + 0.10, Z1 + 0.2)
mod = rim.modifiers.new("hollow", "BOOLEAN")
mod.operation = "DIFFERENCE"
mod.object = cut
mod.solver = "EXACT"
cut.hide_render = True
cut.hide_viewport = True
rim.modifiers.move(rim.modifiers.find("hollow"), 0)

prism("soundboard", inner, Z0 + 0.05, Z0 + 0.13, spruce)
# the gold cast-iron plate with its big holes, plus struts
plate_outline = offset_outline(inner, 0.025)
pl = prism("plate", plate_outline, Z0 + 0.13, Z0 + 0.15, plate, bevel=0.004)
for i, (hx, hy, hr) in enumerate([(0.35, 1.25, 0.10), (0.72, 1.00, 0.12), (0.30, 0.80, 0.11), (1.05, 0.70, 0.09), (0.62, 0.62, 0.08)]):
    hole = cylinder(f"hole{i}", hx, hy, Z0 + 0.10, Z0 + 0.2, hr, mat=None)
    hole.hide_render = True; hole.hide_viewport = True
    m = pl.modifiers.new(f"hole{i}", "BOOLEAN"); m.operation = "DIFFERENCE"; m.object = hole; m.solver = "EXACT"
for a, b in [((0.08, 0.40), (0.25, 1.80)), ((0.55, 0.40), (0.55, 1.55)), ((1.00, 0.40), (0.85, 1.25))]:
    s = rod("strut", (a[0], a[1], Z0 + 0.16), (b[0], b[1], Z0 + 0.16), 0.022, plate, 12)

# strings: copper-wound in the bass, steel above; they run from the dampers to the bentside
bass_strings = bpy.data.curves.new("bass", "CURVE"); bass_strings.dimensions = "3D"; bass_strings.bevel_depth = 0.0016
treble_strings = bpy.data.curves.new("treble", "CURVE"); treble_strings.dimensions = "3D"; treble_strings.bevel_depth = 0.0009
x = 0.10
while x < 1.38:
    end = boundary_y(x, inner) - 0.07
    c = bass_strings if x < 0.42 else treble_strings
    sp = c.splines.new("POLY"); sp.points.add(1)
    zz = Z0 + 0.175
    sp.points[0].co = (x, 0.36, zz, 1)
    sp.points[1].co = (x, max(0.5, end), zz, 1)
    x += 0.0105 if x < 0.42 else 0.0082
for c, m in [(bass_strings, copper), (treble_strings, steel)]:
    o = link(bpy.data.objects.new(c.name, c)); assign(o, m)

box("feltstrip", 0.06, W - 0.06, 0.37, 0.39, Z0 + 0.15, Z0 + 0.18, redfelt)
box("action", 0.04, W - 0.04, 0.05, 0.31, Z0 + 0.0, Z0 + 0.20, lacquer_in)

# lid hinged on the straight (bass) side, propped open
lid_pts = [p for p in outline if p[1] >= 0.30]
lid_outline = [(0.0, 0.30), (W, 0.30)] + [p for p in lid_pts if p[0] > 0.0 or p[1] > 0.31]
lid = prism("lid", lid_outline, 0.0, 0.022, lacquer, bevel=0.005)
lid.location = (0, 0, Z1 + 0.002)
lid.rotation_euler = (0, math.radians(-36), 0)
# prop stick from the rim up to the lid
ang = math.radians(36)
px, py = 1.18, 1.02
lx, lz = px * math.cos(ang), Z1 + px * math.sin(ang)
rod("prop", (lx, py, Z1), (lx, py, lz - 0.005), 0.011, lacquer, 16)

# keyboard: keybed, cheeks, fallboard, 52 white + 36 black keys
box("keybed", 0.0, W, -0.20, 0.06, Z0, Z0 + 0.075, lacquer, bevel=0.004)
box("cheekL", 0.0, 0.065, -0.21, 0.06, Z0, Z0 + 0.15, lacquer, bevel=0.01)
box("cheekR", W - 0.065, W, -0.21, 0.06, Z0, Z0 + 0.15, lacquer, bevel=0.01)
box("fallboard", 0.065, W - 0.065, -0.005, 0.05, Z0 + 0.10, Z0 + 0.19, lacquer, bevel=0.006)
box("namerail", 0.065, W - 0.065, -0.012, 0.0, Z0 + 0.075, Z0 + 0.102, lacquer, bevel=0.002)
keyw = (W - 0.13) / 52.0
names = ["A", "B", "C", "D", "E", "F", "G"]
keys = []      # (object, is_black, centre x) in note order A0..C8
for i in range(52):
    x0 = 0.065 + i * keyw
    keys.append((box(f"w{i}", x0 + 0.0006, x0 + keyw - 0.0006, -0.155, 0.0, Z0 + 0.075, Z0 + 0.098, ivory, bevel=0.0015), False, x0 + keyw / 2))
    if names[i % 7] in "ACDFG" and i < 51:
        cx = x0 + keyw
        keys.append((box(f"b{i}", cx - 0.0068, cx + 0.0068, -0.06, 0.0, Z0 + 0.098, Z0 + 0.111, ebony, bevel=0.0012), True, cx))
assert len(keys) == 88
# dampers over the strings, one per key up to F6 (the top treble has none, like a real grand)
dampers = {}
for k, (_, _, kx) in enumerate(keys[:70]):
    xx = 0.12 + (kx - 0.065) / (W - 0.13) * (1.28 - 0.12)
    dampers[k] = box(f"damper{k}", xx - 0.0055, xx + 0.0055, 0.31, 0.37, Z0 + 0.18, Z0 + 0.23, felt, bevel=0.002)

# music desk
desk = box("desk", 0.42, 1.06, -0.012, 0.012, 0.0, 0.26, lacquer, bevel=0.004)
desk.location = (0, 0.20, Z1 - 0.02)
desk.rotation_euler = (math.radians(-14), 0, 0)
box("deskledge", 0.40, 1.08, 0.13, 0.20, Z1 - 0.03, Z1 - 0.005, lacquer, bevel=0.003)

# legs with brass casters, lyre and pedals
for (lx_, ly_) in [(0.13, 0.05), (W - 0.13, 0.05), (0.40, 1.72)]:
    cylinder("leg", lx_, ly_, 0.075, Z0, 0.055, 0.075, lacquer)
    cylinder("legcap", lx_, ly_, 0.06, 0.09, 0.05, 0.05, brass)
    cylinder("caster", lx_, ly_, 0.0, 0.06, 0.035, 0.035, brass)
for dx in (-0.09, 0.09):
    rod("lyre", (0.74 + dx, 0.36, 0.10), (0.74 + dx * 0.7, 0.36, Z0), 0.018, lacquer, 16)
box("pedalbox", 0.58, 0.90, 0.28, 0.42, 0.06, 0.13, lacquer, bevel=0.01)
for i, dx in enumerate((-0.07, 0.0, 0.07)):
    box(f"pedal{i}", 0.74 + dx - 0.018, 0.74 + dx + 0.018, 0.17, 0.30, 0.075, 0.095, brass, bevel=0.006)

floor(stage)

# light: a big warm key from above front, a cool rim behind, a top spot making a pool of light
area_light("key", (2.6, -2.2, 3.6), (0.75, 0.9, 0.8), 2.6, 520, (1.0, 0.93, 0.85))
area_light("fill", (-2.5, -1.8, 1.6), (0.75, 0.6, 0.9), 2.0, 45, (0.8, 0.85, 1.0))
area_light("rim", (0.4, 3.8, 2.6), (0.75, 1.0, 0.9), 3.0, 700, (0.75, 0.82, 1.0), size_y=0.5)
area_light("strip", (3.4, 1.6, 1.4), (0.75, 1.0, 0.9), 0.4, 150, (1.0, 1.0, 1.0), size_y=2.4)
spot_light("pool", (0.9, 0.6, 5.0), (0.8, 0.9, 0.0), 2600, 34, 0.9, (1.0, 0.95, 0.88), 0.6)

cam = camera((5.0, -3.3, 2.5), (0.95, 0.85, 0.92), lens=38, shift_x=-0.10, shift_y=-0.03)
bpy.context.view_layer.update()

# pressed: the key pivots well behind the fallboard, its front dropping ~15 mm; its damper lifts 22 mm
PIVOT = Vector((0.0, 0.32, Z0 + 0.075))
press = Matrix.Translation(PIVOT) @ Matrix.Rotation(math.atan(0.015 / 0.475), 4, "X") @ Matrix.Translation(-PIVOT)
lift = Matrix.Translation((0.0, 0.0, 0.022))
rest = {o.name: o.matrix_world.copy() for o, _, _ in keys}
rest.update({d.name: d.matrix_world.copy() for d in dampers.values()})


def corners(o):
    return [o.matrix_world @ Vector(c) for c in o.bound_box]


def hull(points):
    pts = sorted(set((round(x, 5), round(y, 5)) for x, y in points))
    if len(pts) < 3:
        return pts
    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p_ in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p_) <= 0: lo.pop()
        lo.append(p_)
    for p_ in reversed(pts):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p_) <= 0: hi.pop()
        hi.append(p_)
    return lo[:-1] + hi[:-1]


def project(points):
    out_ = []
    for p_ in points:
        v = world_to_camera_view(scene, cam, p_)
        out_.append((v.x, 1.0 - v.y))
    return out_


def set_pressed(black):
    for o, is_black, _ in keys:
        o.matrix_world = (press @ rest[o.name]) if is_black == black else rest[o.name]
    for k, d in dampers.items():
        d.matrix_world = (lift @ rest[d.name]) if keys[k][1] == black else rest[d.name]
    bpy.context.view_layer.update()


lines = []
for k, (o, is_black, _) in enumerate(keys):
    up = corners(o)
    o.matrix_world = press @ rest[o.name]; bpy.context.view_layer.update()
    down = corners(o)
    o.matrix_world = rest[o.name]
    pts = hull(project(up + down))
    entry = f"k{k} {int(is_black)} {len(pts)} " + " ".join(f"{x:.5f} {y:.5f}" for x, y in pts)
    if k in dampers:
        d = dampers[k]
        dup = corners(d)
        d.matrix_world = lift @ rest[d.name]; bpy.context.view_layer.update()
        ddown = corners(d)
        d.matrix_world = rest[d.name]
        dpts = hull(project(dup + ddown))
        entry += f" | {len(dpts)} " + " ".join(f"{x:.5f} {y:.5f}" for x, y in dpts)
    lines.append(entry)
bpy.context.view_layer.update()
render(scene, out)
set_pressed(False)
render(scene, out.replace(".png", "_wdown.png"))
set_pressed(True)
render(scene, out.replace(".png", "_bdown.png"))
with open(out.replace(".png", "_keys.txt"), "w") as f:
    f.write("\n".join(lines) + "\n")

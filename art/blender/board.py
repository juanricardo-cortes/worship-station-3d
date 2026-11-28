"""A whole pedalboard per pack: carpeted board, nine pedals with printed names, knob legends and name plates,
real knurled knobs, patch cables between the pedals and a power daisy chain. Orthographic camera tilted 24 degrees
(the same as the knob renders) so the code can draw live pointers and LEDs at the exported positions.

    blender -b -P art/blender/board.py -- art/out/board_<pack>.png <pack> [preview]

Writes board_<pack>.png and board_<pack>_meta.txt (per pedal: top-face rectangle, LED, knob centres and radius,
as fractions of the image width / height).
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector
from common import *

a = sys.argv[sys.argv.index("--") + 1:]
out, pack = a[0], a[1]
preview = len(a) > 2 and a[2] == "preview"
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT = os.path.join(ROOT, "art", "fonts", "Inter-SemiBold.ttf")

COLOURS = {
    "black": (0.016, 0.016, 0.018), "cream": (0.74, 0.68, 0.54), "red": (0.46, 0.025, 0.025), "blue": (0.03, 0.09, 0.40),
    "teal": (0.02, 0.28, 0.28), "purple": (0.20, 0.05, 0.38), "orange": (0.78, 0.23, 0.02), "silver": (0.50, 0.51, 0.53),
    "gold": (0.66, 0.45, 0.11), "green": (0.04, 0.25, 0.07), "pink": (0.72, 0.16, 0.38), "white": (0.78, 0.78, 0.76),
}
LIGHT = {"cream", "silver", "gold", "white"}

# (title, colour, knob legends) per pedal, in board order. Must match the pedal lists in the editors.
BOARDS = {
    "keys": [("PIANO", "black", ["LEVEL", "TONE"]), ("E.PIANO", "orange", ["LEVEL", "TREMOLO"]), ("PAD", "purple", ["LEVEL", "CUTOFF"]),
             ("BELLS", "gold", ["LEVEL", "TONE"]), ("GRAND", "red", ["DEPTH", "HALL"]), ("TONE", "silver", ["PRESENCE", "COMP"]),
             ("CHORUS / DELAY", "teal", ["CHORUS", "DELAY"]), ("REVERB", "blue", ["MIX", "DECAY"]), ("MASTER", "white", ["VOLUME"])],
    "synth": [("OSC", "white", ["DETUNE", "WIDTH"]), ("FILTER", "purple", ["CUTOFF", "RESO"]), ("AMP", "silver", ["ATTACK", "RELEASE"]),
              ("MOTION", "pink", ["DEPTH", "RATE"]), ("ARP", "orange", ["GATE", "OCT"]), ("CHORUS", "teal", ["MIX", "BRIGHT"]),
              ("DELAY", "green", ["MIX", "REPEATS"]), ("SHIMMER", "blue", ["MIX", "SHIMMER"]), ("MASTER", "black", ["VOLUME"])],
    "orchestra": [("STRINGS", "cream", ["LEVEL", "SIZE"]), ("BRASS", "gold", ["LEVEL", "ACCENT"]), ("LOW END", "green", ["LEVEL", "OCT DOWN"]),
                  ("PERCUSSION", "red", ["TIMPANI", "CYMBALS"]), ("PLAYING", "silver", ["HOLD", "SWELL"]), ("TONE", "black", ["PRESENCE", "GLUE"]),
                  ("DELAY", "teal", ["MIX", "REPEATS"]), ("HALL", "blue", ["MIX", "DECAY"]), ("MASTER", "white", ["VOLUME"])],
}
pedals = BOARDS[pack]

scene = reset()
W, L, H = 0.074, 0.120, 0.044
GAP = 0.024
N = len(pedals)
BOARD_W = N * W + (N - 1) * GAP + 0.07
BOARD_D = L + 0.055
IMG_W = 2700
TILT = math.radians(24.0)
ORTHO = BOARD_W + 0.03
view_h = BOARD_D * math.cos(TILT) + 0.09 * math.sin(TILT) + 0.035
IMG_H = int(round(IMG_W * view_h / ORTHO / 2) * 2)
setup_render(scene, IMG_W, IMG_H, samples=192 if preview else 512, preview=preview)
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.0016, 0.0017, 0.0019, 1)   # a near-black stage behind the board
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 1.0
scene.render.film_transparent = False

# --- materials ---------------------------------------------------------------------------------------------
def powder(name, colour):
    m = material(name, colour, rough=0.48, coat=0.25, coat_rough=0.3)
    nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 1400.0; n.inputs["Detail"].default_value = 2.0
    b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.12
    nt.links.new(n.outputs["Fac"], b.inputs["Height"]); nt.links.new(b.outputs["Normal"], p.inputs["Normal"])
    return m


def carpet_material():
    m = material("carpet", (0.018, 0.018, 0.02), rough=0.95)
    nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 2600.0; n.inputs["Detail"].default_value = 6.0
    b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.6
    nt.links.new(n.outputs["Fac"], b.inputs["Height"]); nt.links.new(b.outputs["Normal"], p.inputs["Normal"])
    v = nt.nodes.new("ShaderNodeTexVoronoi"); v.inputs["Scale"].default_value = 900.0
    r = nt.nodes.new("ShaderNodeValToRGB")
    r.color_ramp.elements[0].color = (0.012, 0.012, 0.014, 1); r.color_ramp.elements[1].color = (0.03, 0.03, 0.034, 1)
    nt.links.new(v.outputs["Distance"], r.inputs["Fac"]); nt.links.new(r.outputs["Color"], p.inputs["Base Color"])
    return m


chrome = material("chrome", (0.92, 0.92, 0.94), rough=0.07, metal=1.0)
satin = material("satin", (0.78, 0.78, 0.8), rough=0.28, metal=1.0)
brushed = material("brushed", (0.42, 0.43, 0.45), rough=0.38, metal=1.0, aniso=0.5)
knobmat = material("knob", (0.014, 0.014, 0.015), rough=0.42, coat=0.2, coat_rough=0.3)
lens = material("lens", (0.12, 0.0, 0.0), rough=0.1, coat=1.0)
rubber = material("rubber", (0.012, 0.012, 0.013), rough=0.75)
cable = material("cable", (0.012, 0.012, 0.014), rough=0.45, coat=0.2)
cable_red = material("cablered", (0.25, 0.02, 0.02), rough=0.45, coat=0.2)
gold = material("gold", (0.95, 0.72, 0.32), rough=0.15, metal=1.0)
ink_light = material("inklight", (0.86, 0.86, 0.84), rough=0.5)
ink_dark = material("inkdark", (0.02, 0.02, 0.02), rough=0.5)
plate_dark = material("platedark", (0.01, 0.01, 0.011), rough=0.35, coat=0.6, coat_rough=0.1)
plate_ivory = material("plateivory", (0.78, 0.76, 0.70), rough=0.55, coat=0.3, coat_rough=0.2)
frame_mat = material("frame", (0.30, 0.31, 0.33), rough=0.32, metal=1.0, aniso=0.6)

# --- the board -----------------------------------------------------------------------------------------------
box("frame", -BOARD_W / 2 - 0.012, BOARD_W / 2 + 0.012, -BOARD_D / 2 - 0.012, BOARD_D / 2 + 0.012, -0.022, -0.002, frame_mat, bevel=0.006)
box("carpet", -BOARD_W / 2, BOARD_W / 2, -BOARD_D / 2, BOARD_D / 2, -0.004, 0.0, carpet_material(), bevel=0.002)
floor(material("floor", (0.008, 0.008, 0.009), rough=0.6), size=4.0, z=-0.022)


def text(body, x, y, z, size, mat, font, align="CENTER", width=None, tracking=0.0):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body = body
    cu.font = font
    cu.size = size
    cu.align_x = align
    cu.align_y = "CENTER"
    cu.space_character = 1.0 + tracking
    cu.extrude = 0.00004
    o = link(bpy.data.objects.new("t", cu))
    o.location = (x, y, z)
    assign(o, mat)
    if width is not None:
        bpy.context.view_layer.update()
        if o.dimensions.x > width:
            cu.size = size * width / o.dimensions.x
    return o


def knurled_knob(x, y, z, r, h):
    me = bpy.data.meshes.new("knob")
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=96, radius1=r, radius2=r * 0.94, depth=h)
    for v in bm.verts:
        ang = math.atan2(v.co.y, v.co.x)
        rr = math.hypot(v.co.x, v.co.y)
        if rr > r * 0.5:
            k = 1.0 + 0.035 * math.copysign(abs(math.cos(ang * 24)) ** 0.4, math.cos(ang * 24))
            v.co.x *= k; v.co.y *= k
    bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new("knob", me))
    o.location = (x, y, z + h / 2)
    for p in o.data.polygons: p.use_smooth = True
    bv = o.modifiers.new("bevel", "BEVEL"); bv.width = r * 0.08; bv.segments = 3; bv.limit_method = "ANGLE"
    assign(o, knobmat)
    # a smooth domed top face where the pointer is drawn
    cylinder("knobtop", x, y, z + h, z + h + 0.0006, r * 0.80, r * 0.78, knobmat, 64)
    return z + h + 0.0006


font = bpy.data.fonts.load(FONT)
cam = None
geoms = []
xs = [-BOARD_W / 2 + 0.035 + W / 2 + i * (W + GAP) for i in range(N)]
for i, (title, colour, legends) in enumerate(pedals):
    cx, cy = xs[i], -0.008
    mat = powder(f"coat{i}", COLOURS[colour])
    ink = ink_dark if colour in LIGHT else ink_light
    box(f"body{i}", cx - W / 2, cx + W / 2, cy - L / 2, cy + L / 2, 0.003, H, mat, bevel=0.0065, segments=6)
    for fx in (-W / 2 + 0.008, W / 2 - 0.008):
        for fy in (-L / 2 + 0.01, L / 2 - 0.01):
            cylinder("foot", cx + fx, cy + fy, 0.0, 0.0035, 0.0055, mat=rubber)
    # name plate: brushed aluminium on dark pedals, gloss black on light ones
    plate_mat = plate_dark if colour in LIGHT else plate_ivory
    plate_ink = ink_light if colour in LIGHT else ink_dark
    py = cy - 0.012
    box(f"plate{i}", cx - W / 2 + 0.008, cx + W / 2 - 0.008, py - 0.0085, py + 0.0085, H - 0.0002, H + 0.0006, plate_mat, bevel=0.0012)
    for sx in (-1, 1):
        cylinder("rivet", cx + sx * (W / 2 - 0.0115), py, H + 0.0006, H + 0.0011, 0.0011, mat=chrome, verts=16)
    text(title, cx, py, H + 0.00065, 0.0068, plate_ink, font, width=W - 0.026, tracking=0.08)
    # knobs and their legends
    n = len(legends)
    kxs = [0.0] if n == 1 else [-0.0175, 0.0175] if n == 2 else [-0.023, 0.0, 0.023]
    kr = 0.0105 if n == 1 else 0.0092 if n == 2 else 0.0078
    ky = cy + 0.027
    knobs = []
    for j, (kx, legend) in enumerate(zip(kxs, legends)):
        top = knurled_knob(cx + kx, ky, H, kr, 0.0105)
        knobs.append((cx + kx, ky, top, kr * 0.80))
        text(legend, cx + kx, ky - kr - 0.0052, H + 0.00002, 0.0031, ink, font, width=0.024 if n > 1 else 0.04, tracking=0.06)
        # printed scale around the knob
        for t in range(11):
            ang = math.radians(-135 + 27 * t)
            rr = kr + 0.0028
            dot = cylinder("tick", cx + kx + rr * math.sin(ang), ky + rr * math.cos(ang), H, H + 0.00003, 0.00045 if t % 5 else 0.0007, mat=ink, verts=12)
    # LED with a chrome bezel; the light itself is drawn by the code
    led = (cx, cy + L / 2 - 0.0085)
    cylinder("ledbezel", led[0], led[1], H, H + 0.0016, 0.0031, mat=chrome, verts=32)
    cylinder("led", led[0], led[1], H + 0.0016, H + 0.0021, 0.0020, mat=lens, verts=32)
    # footswitch
    fs = (cx, cy - L / 2 + 0.024)
    cylinder("nut", fs[0], fs[1], H, H + 0.0035, 0.0098, mat=satin, verts=6)
    cylinder("collar", fs[0], fs[1], H + 0.0035, H + 0.011, 0.0068, mat=satin, verts=48)
    cylinder("button", fs[0], fs[1], H + 0.011, H + 0.0155, 0.0062, 0.0057, chrome, 64)
    # jacks on both sides, DC jack at the back
    for side in (-1, 1):
        j = cylinder("jack", 0, 0, 0, 0.0035, 0.0058, mat=satin, verts=6)
        j.rotation_euler = (0, math.radians(90), 0)
        j.location = (cx + side * (W / 2 + 0.0017), cy + 0.022, H * 0.6)
    dc = cylinder("dc", 0, 0, 0, 0.004, 0.0042, mat=satin, verts=24)
    dc.rotation_euler = (math.radians(90), 0, 0)
    dc.location = (cx + 0.016, cy + L / 2 + 0.002, H * 0.7)
    geoms.append({"rect": (cx - W / 2, cy - L / 2, cx + W / 2, cy + L / 2), "led": led, "knobs": knobs})


def bezier_cable(points, radius, mat):
    cu = bpy.data.curves.new("cable", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = radius; cu.bevel_resolution = 4
    sp = cu.splines.new("BEZIER"); sp.bezier_points.add(len(points) - 1)
    for bp, p in zip(sp.bezier_points, points):
        bp.co = p; bp.handle_left_type = bp.handle_right_type = "AUTO"
    o = link(bpy.data.objects.new("cable", cu)); assign(o, mat)
    return o


def plug(x, y, z, direction):
    # right-angle plug: barrel out of the jack, then the boot turning towards the back of the board
    rod("barrel", (x, y, z), (x + direction * 0.009, y, z), 0.0042, gold, 24)
    rod("boot", (x + direction * 0.009, y, z), (x + direction * 0.009, y + 0.012, z - 0.004), 0.0052, rubber, 24)
    return (x + direction * 0.009, y + 0.012, z - 0.004)


# patch cables: pedal i's output (left) to pedal i-1's input (right), arching over the carpet behind the jacks
jz = H * 0.6
for i in range(1, N):
    a_ = plug(xs[i] - W / 2 - 0.0017, 0.014, jz, -1)
    b_ = plug(xs[i - 1] + W / 2 + 0.0017, 0.014, jz, 1)
    mid = ((a_[0] + b_[0]) / 2, BOARD_D / 2 - 0.012, 0.004)
    bezier_cable([a_, (a_[0] - 0.002, a_[1] + 0.02, 0.006), mid, (b_[0] + 0.002, b_[1] + 0.02, 0.006), b_], 0.0026, cable_red if i % 3 == 0 else cable)
# input and output cables leaving the board
for xx, d in ((xs[-1] + W / 2 + 0.0017, 1), (xs[0] - W / 2 - 0.0017, -1)):
    s = plug(xx, 0.014, jz, d)
    bezier_cable([s, (s[0] + d * 0.01, s[1] + 0.03, 0.006), (s[0] + d * 0.03, BOARD_D / 2 + 0.03, 0.002)], 0.0028, cable)
# power daisy chain along the back
for i in range(N):
    p0 = (xs[i] + 0.016, -0.008 + L / 2 + 0.006, H * 0.7)
    bezier_cable([p0, (p0[0], p0[1] + 0.012, 0.012), (p0[0] + 0.012, BOARD_D / 2 - 0.004, 0.003), (p0[0] + 0.05, BOARD_D / 2 - 0.003, 0.003)], 0.0014, cable)

# --- light and camera ------------------------------------------------------------------------------------------
area_light("key", (-0.35, -0.35, 0.75), (0, 0, 0.02), 0.6, 7, (1.0, 0.96, 0.9))
area_light("fill", (0.45, -0.4, 0.3), (0, 0, 0.02), 0.5, 1.5, (0.85, 0.9, 1.0))
area_light("rim", (0.0, 0.55, 0.35), (0, 0, 0.02), 0.9, 4, (1, 1, 1), size_y=0.1)
area_light("top", (0.0, 0.0, 0.9), (0, 0, 0.0), 1.2, 2.5, (1, 1, 1), size_y=0.3)

cam = camera((0, -math.sin(TILT), math.cos(TILT)), (0, 0, 0.0), ortho_scale=ORTHO)
cam.data.shift_y = 0.012 / ORTHO
bpy.context.view_layer.update()


def frac(p):
    v = world_to_camera_view(scene, cam, Vector(p))
    return v.x, 1.0 - v.y


lines = [f"count {N}", f"aspect {IMG_H / IMG_W:.6f}"]
for i, g in enumerate(geoms):
    x0, y0, x1, y1 = g["rect"]
    l, t = frac((x0, y1, H)); r, b = frac((x1, y0, 0.0))
    lines.append(f"p{i} {l:.6f} {t:.6f} {r:.6f} {b:.6f}")
    lx, ly = frac((g["led"][0], g["led"][1], H + 0.0021))
    lines.append(f"p{i}_led {lx:.6f} {ly:.6f}")
    for j, (kx, ky, kz, kr) in enumerate(g["knobs"]):
        fx, fy = frac((kx, ky, kz))
        lines.append(f"p{i}_k{j} {fx:.6f} {fy:.6f} {kr / ORTHO:.6f}")
render(scene, out)
with open(out.replace(".png", "_meta.txt"), "w") as f:
    f.write("\n".join(lines) + "\n")
print("BOARD", pack, IMG_W, IMG_H)

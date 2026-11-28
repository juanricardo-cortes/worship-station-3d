"""A whole pedalboard per pack, built to look like a real rig on a stage floor: die-cast enclosures in three sizes,
real finishes (metal flake, hammertone, gloss and satin powder coat, raw aluminium) with worn edges, scratches and
grime, graphics screen-printed straight onto the paint, several knob styles, pancake patch plugs and DC power plugs,
on a slatted aluminium board with hook-and-loop, lit by a warm stage spot with a cool rim. Perspective camera.

    blender -b -P art/blender/board.py -- art/out/board_<pack>.png <pack> [preview]

Writes board_<pack>.png and board_<pack>_meta.txt. Per pedal: its bounding box, LED, the top-face squash (minor /
major axis of a circle on the top face), and per knob its centre, top radius and whether its pointer is dark
(all as fractions of the image width / height).
"""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector, Matrix
from common import *

a = sys.argv[sys.argv.index("--") + 1:]
out, pack = a[0], a[1]
preview = len(a) > 2 and a[2] == "preview"
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WINFONTS = os.path.join(os.environ.get("WINDIR", "C:\\Windows"), "Fonts")
random.seed(sum(map(ord, pack)))


def font_path(name):
    if name == "inter":
        return os.path.join(ROOT, "art", "fonts", "Inter-SemiBold.ttf")
    return os.path.join(WINFONTS, name)


# --- the pedals ----------------------------------------------------------------------------------------------
# Die-cast enclosure sizes (width, depth, height in metres), like the common Hammond-style boxes.
SIZES = {"B": (0.060, 0.112, 0.031), "125B": (0.066, 0.122, 0.039), "BB": (0.094, 0.119, 0.034)}

# (paint colour, finish). Linear RGB.
PAINTS = {
    "black": ((0.010, 0.010, 0.011), "hammer"), "cream": ((0.60, 0.52, 0.36), "satin"), "red": ((0.36, 0.022, 0.018), "flake"),
    "blue": ((0.020, 0.060, 0.26), "flake"), "teal": ((0.025, 0.19, 0.18), "gloss"), "purple": ((0.10, 0.030, 0.22), "flake"),
    "orange": ((0.62, 0.15, 0.015), "gloss"), "silver": ((0.62, 0.62, 0.64), "raw"), "gold": ((0.50, 0.32, 0.085), "flake"),
    "green": ((0.025, 0.13, 0.045), "hammer"), "pink": ((0.52, 0.12, 0.24), "satin"), "white": ((0.66, 0.65, 0.60), "satin"),
}
LIGHT = {"cream", "silver", "gold", "white"}

# Pedal: title, colour, knob legends, enclosure, knob style, title font, graphic, maker line.
# Must match the pedal lists (and knob order) in the editors.
def P(title, colour, legends, size="B", knob="knurl", font="bahnschrift.ttf", graphic="plain", maker="WORSHIP STATION"):
    return dict(title=title, colour=colour, legends=legends, size=size, knob=knob, font=font, graphic=graphic, maker=maker)


BOARDS = {
    "keys": [
        P("PIANO", "black", ["LEVEL", "TONE"], "125B", "cream", "georgiaz.ttf", "border", "hand wired"),
        P("E.PIANO", "orange", ["LEVEL", "TREMOLO"], "B", "davies", "ROCKEB.TTF", "stripe"),
        P("PAD", "purple", ["LEVEL", "CUTOFF"], "B", "knurl", "ariblk.ttf", "plain", "ambient series"),
        P("BELLS", "gold", ["LEVEL", "TONE"], "B", "davies", "georgiab.ttf", "ring"),
        P("GRAND", "red", ["DEPTH", "HALL"], "125B", "chrome", "GILLUBCD.TTF", "plain", "hand wired"),
        P("TONE", "silver", ["PRESENCE", "COMP"], "B", "davies", "bahnschrift.ttf", "border", "WS AUDIO"),
        P("CHORUS / DELAY", "teal", ["CHORUS", "DELAY"], "BB", "knurl", "trebucbd.ttf", "stripe", "dual effect"),
        P("REVERB", "blue", ["MIX", "DECAY"], "BB", "cream", "BRITANIC.TTF", "ring", "spring & hall"),
        P("MASTER", "white", ["VOLUME"], "B", "davies", "STENCIL.TTF", "plain", "WORSHIP STATION"),
    ],
    "synth": [
        P("OSC", "white", ["DETUNE", "WIDTH"], "B", "davies", "ariblk.ttf", "stripe"),
        P("FILTER", "purple", ["CUTOFF", "RESO"], "125B", "knurl", "GILLUBCD.TTF", "plain", "ladder filter"),
        P("AMP", "silver", ["ATTACK", "RELEASE"], "B", "davies", "bahnschrift.ttf", "border", "WS AUDIO"),
        P("MOTION", "pink", ["DEPTH", "RATE"], "B", "cream", "BRITANIC.TTF", "ring"),
        P("ARP", "orange", ["GATE", "OCT"], "B", "knurl", "impact.ttf", "stripe", "sequencer"),
        P("CHORUS", "teal", ["MIX", "BRIGHT"], "B", "chrome", "trebucbd.ttf", "plain"),
        P("DELAY", "green", ["MIX", "REPEATS"], "125B", "cream", "ROCKEB.TTF", "border", "analog voiced"),
        P("SHIMMER", "blue", ["MIX", "SHIMMER"], "BB", "knurl", "georgiaz.ttf", "ring", "octave reverb"),
        P("MASTER", "black", ["VOLUME"], "B", "cream", "STENCIL.TTF", "plain"),
    ],
    "orchestra": [
        P("STRINGS", "cream", ["LEVEL", "SIZE"], "125B", "davies", "georgiaz.ttf", "border", "hand wired"),
        P("BRASS", "gold", ["LEVEL", "ACCENT"], "B", "davies", "ROCKEB.TTF", "stripe"),
        P("LOW END", "green", ["LEVEL", "OCT DOWN"], "B", "knurl", "GILLUBCD.TTF", "plain", "sub octave"),
        P("PERCUSSION", "red", ["TIMPANI", "CYMBALS"], "BB", "chrome", "ariblk.ttf", "stripe"),
        P("PLAYING", "silver", ["HOLD", "SWELL"], "B", "davies", "bahnschrift.ttf", "border", "WS AUDIO"),
        P("TONE", "black", ["PRESENCE", "GLUE"], "B", "cream", "trebucbd.ttf", "plain"),
        P("DELAY", "teal", ["MIX", "REPEATS"], "B", "knurl", "BRITANIC.TTF", "ring"),
        P("HALL", "blue", ["MIX", "DECAY"], "BB", "cream", "georgiab.ttf", "border", "concert hall"),
        P("MASTER", "white", ["VOLUME"], "B", "davies", "STENCIL.TTF", "plain"),
    ],
}
TAPE_LABEL = {"keys": "KEYS", "synth": "SYNTH", "orchestra": "ORCH"}
pedals = BOARDS[pack]
N = len(pedals)

scene = reset()
GAP = 0.026
widths = [SIZES[p["size"]][0] for p in pedals]
ROW_W = sum(widths) + GAP * (N - 1)
BOARD_W = ROW_W + 0.07
BOARD_D = 0.178
SLOPE = math.radians(6.0)
IMG_W = 2700
setup_render(scene, IMG_W, 800, samples=160 if preview else 640, preview=preview)
scene.render.film_transparent = False
scene.cycles.max_bounces = 8
scene.cycles.glossy_bounces = 4
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.0025, 0.0024, 0.0028, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 1.0


# --- shader helpers --------------------------------------------------------------------------------------------
class NT:
    """Small node-tree builder around a Principled BSDF."""
    def __init__(self, m):
        self.m, self.nt = m, m.node_tree
        self.p = self.nt.nodes["Principled BSDF"]
        self.coord = self.nt.nodes.new("ShaderNodeTexCoord").outputs["Object"]

    def node(self, kind, **inputs):
        n = self.nt.nodes.new(kind)
        for k, v in inputs.items():
            if k in n.inputs:
                n.inputs[k].default_value = v
            else:
                setattr(n, k, v)
        return n

    def link(self, a, b): self.nt.links.new(a, b)

    def noise(self, scale, detail=2.0, rough=0.5, stretch=None):
        n = self.node("ShaderNodeTexNoise", Scale=scale, Detail=detail, Roughness=rough)
        src = self.coord
        if stretch is not None:
            mp = self.node("ShaderNodeMapping")
            mp.inputs["Scale"].default_value = stretch
            self.link(self.coord, mp.inputs["Vector"]); src = mp.outputs["Vector"]
        self.link(src, n.inputs["Vector"])
        return n

    def ramp(self, src, stops):
        r = self.node("ShaderNodeValToRGB")
        els = r.color_ramp.elements
        while len(els) < len(stops): els.new(0.5)
        for e, (pos, col) in zip(els, stops):
            e.position = pos
            e.color = col if len(col) == 4 else (*col, 1) if isinstance(col, tuple) else (col, col, col, 1)
        self.link(src, r.inputs["Fac"])
        return r

    def mix(self, fac, a, b, blend="MIX"):
        m = self.node("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        self.link(fac, m.inputs[0])
        for sock, v in ((m.inputs[6], a), (m.inputs[7], b)):
            if isinstance(v, tuple): sock.default_value = (*v, 1) if len(v) == 3 else v
            else: self.link(v, sock)
        return m.outputs[2]

    def mixf(self, fac, a, b):
        m = self.node("ShaderNodeMix", data_type="FLOAT")
        self.link(fac, m.inputs[0])
        for sock, v in ((m.inputs[2], a), (m.inputs[3], b)):
            if isinstance(v, (int, float)): sock.default_value = v
            else: self.link(v, sock)
        return m.outputs[0]

    def bump(self, height, strength, distance=0.001, normal=None):
        b = self.node("ShaderNodeBump", Strength=strength, Distance=distance)
        self.link(height, b.inputs["Height"])
        if normal is not None: self.link(normal, b.inputs["Normal"])
        return b.outputs["Normal"]

    def math(self, op, x, y=None):
        n = self.node("ShaderNodeMath", operation=op)
        for sock, v in ((n.inputs[0], x), (n.inputs[1], y)):
            if v is None: continue
            if isinstance(v, (int, float)): sock.default_value = v
            else: self.link(v, sock)
        return n.outputs[0]


def paint(name, colour, finish):
    """Powder coat / paint over die-cast aluminium, with chipped edges, scratches and grime in the corners."""
    m = material(name, colour, rough=0.45)
    t = NT(m); p = t.p
    alu = (0.55, 0.55, 0.57)
    # edges: AO looking inwards is low on convex edges -> where paint chips; noise breaks it into chips
    edge = t.node("ShaderNodeAmbientOcclusion", inside=True, only_local=True, samples=8, Distance=0.0025)
    edge_m = t.ramp(edge.outputs["AO"], [(0.0, (1, 1, 1)), (0.35, (0, 0, 0))])
    chips = t.ramp(t.noise(260.0, 6.0, 0.7).outputs["Fac"], [(0.5, (0, 0, 0)), (0.62, (1, 1, 1))])
    wear = t.math("MULTIPLY", edge_m.outputs["Color"], chips.outputs["Color"])
    wear = t.math("MINIMUM", wear, 1.0)
    # grime: dark in corners and crevices
    cav = t.node("ShaderNodeAmbientOcclusion", only_local=False, samples=8, Distance=0.006)
    grime = t.ramp(cav.outputs["AO"], [(0.0, (0.45, 0.43, 0.40)), (0.8, (1, 1, 1))])
    # fine scratches: thin streaks in random directions
    s1 = t.ramp(t.noise(90.0, 3.0, 0.5, stretch=(1.0, 22.0, 1.0)).outputs["Fac"], [(0.49, (0, 0, 0)), (0.5, (1, 1, 1)), (0.51, (0, 0, 0))])
    s2 = t.ramp(t.noise(70.0, 3.0, 0.5, stretch=(18.0, 1.0, 1.0)).outputs["Fac"], [(0.495, (0, 0, 0)), (0.5, (1, 1, 1)), (0.505, (0, 0, 0))])
    scratches = t.math("MAXIMUM", s1.outputs["Color"], s2.outputs["Color"])
    scratches = t.math("MULTIPLY", scratches, 0.6)
    # smudges / dust in the roughness
    smudge = t.ramp(t.noise(35.0, 4.0, 0.6).outputs["Fac"], [(0.35, (0, 0, 0)), (0.75, (1, 1, 1))])

    base_rough, metal, coat, height, bump_s, bump_d = 0.45, 0.0, 0.0, None, 0.0, 0.001
    if finish == "hammer":
        base_rough, metal, coat = 0.32, 0.55, 0.0
        height = t.noise(110.0, 3.0, 0.55).outputs["Fac"]; bump_s, bump_d = 0.55, 0.0012
    elif finish == "flake":
        base_rough, metal, coat = 0.38, 0.65, 1.0
        v = t.node("ShaderNodeTexVoronoi", Scale=5200.0)
        t.link(t.coord, v.inputs["Vector"])
        height = v.outputs["Distance"]; bump_s, bump_d = 0.35, 0.0002
    elif finish == "gloss":
        base_rough, metal, coat = 0.35, 0.0, 1.0
        height = t.noise(900.0, 2.0, 0.5).outputs["Fac"]; bump_s, bump_d = 0.08, 0.0004
    elif finish == "satin":
        base_rough, metal, coat = 0.5, 0.0, 0.25
        height = t.noise(1500.0, 2.0, 0.5).outputs["Fac"]; bump_s, bump_d = 0.12, 0.0003
    elif finish == "raw":
        base_rough, metal, coat = 0.3, 1.0, 0.0
        p.inputs["Anisotropic"].default_value = 0.6
        height = t.noise(40.0, 2.0, 0.5, stretch=(1.0, 300.0, 1.0)).outputs["Fac"]; bump_s, bump_d = 0.15, 0.0003

    col = t.mix(scratches, colour, tuple(min(1.0, c * 1.6 + 0.04) for c in colour))
    col = t.mix(wear, col, alu)
    gm = t.node("ShaderNodeMix", data_type="RGBA", blend_type="MULTIPLY"); gm.inputs[0].default_value = 1.0
    t.link(col, gm.inputs[6]); t.link(grime.outputs["Color"], gm.inputs[7])
    t.link(gm.outputs[2], p.inputs["Base Color"])

    rough = t.mixf(smudge.outputs["Color"], base_rough, base_rough + 0.12)
    rough = t.mixf(scratches, rough, 0.6)
    rough = t.mixf(wear, rough, 0.3)
    t.link(rough, p.inputs["Roughness"])
    t.link(t.mixf(wear, metal, 1.0), p.inputs["Metallic"])
    if coat > 0:
        p.inputs["Coat Weight"].default_value = coat
        cr = t.mixf(smudge.outputs["Color"], 0.06, 0.2)
        t.link(t.mixf(scratches, cr, 0.45), p.inputs["Coat Roughness"])
    if height is not None:
        t.link(t.bump(height, bump_s, bump_d), p.inputs["Normal"])
    return m


def ink(name, colour, rough=0.55):
    m = material(name, colour, rough=rough)
    t = NT(m)
    worn = t.ramp(t.noise(400.0, 6.0, 0.7).outputs["Fac"], [(0.62, (0, 0, 0)), (0.7, (1, 1, 1))])
    # printed ink wears through to whatever is underneath: fake it by darkening/lightening a touch
    t.link(t.mix(worn.outputs["Color"], colour, tuple(c * 0.75 for c in colour)), t.p.inputs["Base Color"])
    return m


def worn_metal(name, colour, rough, aniso=0.0):
    m = material(name, colour, rough=rough, metal=1.0, aniso=aniso)
    t = NT(m)
    sm = t.ramp(t.noise(60.0, 5.0, 0.6).outputs["Fac"], [(0.3, (0, 0, 0)), (0.8, (1, 1, 1))])
    t.link(t.mixf(sm.outputs["Color"], rough, rough + 0.18), t.p.inputs["Roughness"])
    return m


def velcro_material():
    m = material("velcro", (0.012, 0.012, 0.013), rough=1.0)
    t = NT(m); p = t.p
    p.inputs["Sheen Weight"].default_value = 1.0
    p.inputs["Sheen Roughness"].default_value = 0.6
    p.inputs["Sheen Tint"].default_value = (0.5, 0.5, 0.55, 1)
    fuzz = t.noise(3000.0, 8.0, 0.8)
    dust = t.ramp(t.noise(60.0, 4.0, 0.6).outputs["Fac"], [(0.55, (0.010, 0.010, 0.011)), (0.8, (0.03, 0.028, 0.026))])
    t.link(dust.outputs["Color"], p.inputs["Base Color"])
    t.link(t.bump(fuzz.outputs["Fac"], 0.9, 0.001), p.inputs["Normal"])
    return m


def floor_material():
    """Dark painted stage plywood: planks, grain, scuffs and a satin sheen that's worn in patches."""
    m = material("stage", (0.02, 0.018, 0.016), rough=0.5)
    t = NT(m); p = t.p
    br = t.node("ShaderNodeTexBrick", offset=0.37, squash=1.0)
    br.inputs["Scale"].default_value = 1.0
    br.inputs["Mortar Size"].default_value = 0.0012
    br.inputs["Brick Width"].default_value = 1.2
    br.inputs["Row Height"].default_value = 0.145
    br.inputs["Color1"].default_value = (0.010, 0.0088, 0.0075, 1)
    br.inputs["Color2"].default_value = (0.014, 0.0118, 0.0095, 1)
    br.inputs["Mortar"].default_value = (0.004, 0.004, 0.004, 1)
    t.link(t.coord, br.inputs["Vector"])
    grain = t.ramp(t.noise(30.0, 8.0, 0.65, stretch=(1.0, 40.0, 1.0)).outputs["Fac"], [(0.3, (0.75, 0.75, 0.75)), (0.7, (1.15, 1.15, 1.15))])
    gm = t.node("ShaderNodeMix", data_type="RGBA", blend_type="MULTIPLY"); gm.inputs[0].default_value = 1.0
    t.link(br.outputs["Color"], gm.inputs[6]); t.link(grain.outputs["Color"], gm.inputs[7])
    scuff = t.ramp(t.noise(14.0, 6.0, 0.7).outputs["Fac"], [(0.45, (0, 0, 0)), (0.7, (1, 1, 1))])
    t.link(t.mix(scuff.outputs["Color"], gm.outputs[2], (0.022, 0.020, 0.018)), p.inputs["Base Color"])
    t.link(t.mixf(scuff.outputs["Color"], 0.55, 0.85), p.inputs["Roughness"])
    p.inputs["Specular IOR Level"].default_value = 0.3
    t.link(t.bump(br.outputs["Fac"], 0.6, 0.002), p.inputs["Normal"])
    return m


def cloth_tape():
    m = material("gaffer", (0.025, 0.025, 0.027), rough=0.55)
    t = NT(m)
    weave = t.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction="X")
    weave.inputs["Scale"].default_value = 900.0
    t.link(t.coord, weave.inputs["Vector"])
    weave2 = t.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction="Y")
    weave2.inputs["Scale"].default_value = 900.0
    t.link(t.coord, weave2.inputs["Vector"])
    h = t.math("ADD", weave.outputs["Fac"], weave2.outputs["Fac"])
    t.link(t.bump(h, 0.25, 0.0002), t.p.inputs["Normal"])
    return m


chrome = worn_metal("chrome", (0.92, 0.92, 0.94), 0.06)
satin_nickel = worn_metal("nickel", (0.75, 0.74, 0.72), 0.22)
brushed_alu = worn_metal("brushedalu", (0.78, 0.78, 0.8), 0.3, aniso=0.7)
black_plastic = material("plastic", (0.012, 0.012, 0.013), rough=0.42, coat=0.2, coat_rough=0.35)
ivory = material("ivory", (0.62, 0.56, 0.42), rough=0.4, coat=0.3, coat_rough=0.25)
lens = material("lens", (0.25, 0.008, 0.006), rough=0.05, coat=1.0)
rubber = material("rubber", (0.014, 0.014, 0.015), rough=0.7)
anodized = worn_metal("anodized", (0.035, 0.035, 0.038), 0.35, aniso=0.4)
velcro = velcro_material()
shadow_black = material("void", (0.004, 0.004, 0.004), rough=0.9)
gold_tip = worn_metal("goldtip", (0.95, 0.72, 0.36), 0.15)
cable_mats = [material("cable_black", (0.010, 0.010, 0.011), rough=0.45, coat=0.25, coat_rough=0.3),
              material("cable_red", (0.16, 0.012, 0.012), rough=0.5, coat=0.2, coat_rough=0.3),
              material("cable_purple", (0.05, 0.02, 0.10), rough=0.5, coat=0.2, coat_rough=0.3)]
marker = material("marker", (0.75, 0.75, 0.72), rough=0.6)

rig = link(bpy.data.objects.new("rig", None))      # everything on the board hangs off this (tilted) empty
board_objs = []


def on_board(o):
    board_objs.append(o)
    return o


def text(body, x, y, z, size, mat, font, align="CENTER", width=None, tracking=0.0, rot=0.0):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body = body
    cu.font = bpy.data.fonts.load(font, check_existing=True)
    cu.size = size
    cu.align_x = align
    cu.align_y = "CENTER"
    cu.space_character = 1.0 + tracking
    cu.extrude = 0.00003
    o = link(bpy.data.objects.new("t", cu))
    o.location = (x, y, z)
    o.rotation_euler = (0, 0, rot)
    assign(o, mat)
    if width is not None:
        bpy.context.view_layer.update()
        if o.dimensions.x > width:
            cu.size = size * width / o.dimensions.x
    return o


def flat_shape(name, outline, z, mat, thick=0.00003):
    return prism(name, outline, z, z + thick, mat)


def rect_outline(x0, y0, x1, y1, r=0.002, per=6):
    pts = []
    for cx, cy, a0 in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        for k in range(per + 1):
            ang = math.radians(a0 + 90 * k / per)
            pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    return pts


def ring_outline(cx, cy, r, n=96):
    return [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n)]


def frame_shape(name, outer, inner, z, mat):
    """A flat printed frame: the outer outline minus the inner one (bridged as one face loop)."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    vo = [bm.verts.new((x, y, z)) for x, y in outer]
    vi = [bm.verts.new((x, y, z)) for x, y in inner]
    n = len(outer)
    for k in range(n):
        bm.faces.new((vo[k], vo[(k + 1) % n], vi[(k + 1) % n], vi[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        if f.normal.z < 0: f.normal_flip()
    bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new(name, me))
    assign(o, mat)
    return o


def enclosure(name, cx, cy, w, l, h, mat):
    """Die-cast box: slight draft (top a little smaller than the base), rounded edges, separate bottom plate."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    draft = 0.0012
    for v in bm.verts:
        top = v.co.z > 0
        v.co.x = math.copysign(w / 2 - (draft if top else 0.0), v.co.x)
        v.co.y = math.copysign(l / 2 - (draft if top else 0.0), v.co.y)
        v.co.z = h if top else 0.0035
    bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new(name, me))
    o.location = (cx, cy, 0.0)
    bv = o.modifiers.new("bevel", "BEVEL"); bv.width = 0.0042; bv.segments = 7; bv.limit_method = "ANGLE"
    smooth(o)
    assign(o, mat)
    # bottom plate, a hair smaller, with a dark seam between it and the casting
    box(name + "_lid", cx - w / 2 + 0.0006, cx + w / 2 - 0.0006, cy - l / 2 + 0.0006, cy + l / 2 - 0.0006, 0.0015, 0.0034, satin_nickel, bevel=0.0012)
    box(name + "_seam", cx - w / 2 + 0.0012, cx + w / 2 - 0.0012, cy - l / 2 + 0.0012, cy + l / 2 - 0.0012, 0.0030, 0.0040, shadow_black)
    box(name + "_velcro", cx - w / 2 + 0.006, cx + w / 2 - 0.006, cy - l / 2 + 0.01, cy + l / 2 - 0.01, 0.0, 0.0016, velcro)
    return o


def ribbed(name, x, y, z0, r0, r1, h, ribs, depth, mat, segs=None):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segs or ribs * 4, radius1=r0, radius2=r1, depth=h)
    for v in bm.verts:
        rr = math.hypot(v.co.x, v.co.y)
        if rr > min(r0, r1) * 0.6:
            ang = math.atan2(v.co.y, v.co.x)
            k = 1.0 + depth * math.copysign(abs(math.cos(ang * ribs)) ** 0.5, math.cos(ang * ribs))
            v.co.x *= k; v.co.y *= k
    bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new(name, me))
    o.location = (x, y, z0 + h / 2)
    for p in o.data.polygons: p.use_smooth = True
    bv = o.modifiers.new("bevel", "BEVEL"); bv.width = min(r0, r1) * 0.07; bv.segments = 3; bv.limit_method = "ANGLE"
    assign(o, mat)
    return o


def dome(name, x, y, z, r, hgt, mat, segs=64):
    """A shallow spherical cap sitting on z."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=16, radius=1.0)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -0.01], context="VERTS")
    for v in bm.verts:
        v.co.x *= r; v.co.y *= r; v.co.z *= hgt
    bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new(name, me))
    o.location = (x, y, z)
    for p in o.data.polygons: p.use_smooth = True
    assign(o, mat)
    return o


def knob(style, x, y, z, r):
    """Returns (top z, top radius, dark pointer?)."""
    if style == "knurl":       # black knurled skirtless knob with a brushed aluminium cap
        h = 0.0125
        ribbed("knob", x, y, z, r, r * 0.95, h, 30, 0.03, black_plastic)
        cylinder("cap", x, y, z + h, z + h + 0.0007, r * 0.74, r * 0.72, brushed_alu, 64)
        return z + h + 0.0007, r * 0.72, True
    if style == "davies":      # ribbed black knob on a flared skirt
        cylinder("skirt", x, y, z, z + 0.0028, r * 1.32, r * 1.22, black_plastic, 96)
        h = 0.0115
        ribbed("knob", x, y, z + 0.0028, r * 0.98, r * 0.84, h, 36, 0.04, black_plastic)
        cylinder("top", x, y, z + 0.0028 + h, z + 0.0032 + h, r * 0.72, r * 0.70, black_plastic, 64)
        return z + 0.0032 + h, r * 0.70, False
    if style == "cream":       # vintage ivory knob, fine ribs, domed top
        h = 0.011
        ribbed("knob", x, y, z, r, r * 0.92, h, 48, 0.015, ivory)
        dome("top", x, y, z + h, r * 0.86, 0.0016, ivory)
        return z + h + 0.0016, r * 0.8, True
    # chrome: polished domed cap on a black body
    h = 0.010
    ribbed("knob", x, y, z, r, r * 0.97, h, 24, 0.02, black_plastic)
    cylinder("collar", x, y, z + h, z + h + 0.0012, r * 0.95, r * 0.9, chrome, 64)
    dome("cap", x, y, z + h + 0.0012, r * 0.9, 0.0022, chrome)
    return z + h + 0.0034, r * 0.62, True


def footswitch(x, y, z):
    cylinder("washer", x, y, z, z + 0.0008, 0.0085, mat=satin_nickel, verts=48)
    cylinder("nut", x, y, z + 0.0008, z + 0.0038, 0.0078, mat=chrome, verts=6)
    ribbed("thread", x, y, z + 0.0038, 0.0062, 0.0062, 0.0062, 40, 0.012, satin_nickel)
    cylinder("plunger", x, y, z + 0.010, z + 0.0135, 0.0056, 0.0052, chrome, 64)
    dome("button", x, y, z + 0.0135, 0.0052, 0.0011, chrome)


def plug(x, y, z, direction, cable_dir):
    """A pancake patch plug in a side jack. Returns where its cable leaves the rim."""
    rod("tipnut", (x, y, z), (x + direction * 0.0018, y, z), 0.0052, chrome, 6)
    rod("sleeve", (x + direction * 0.0018, y, z), (x + direction * 0.0035, y, z), 0.0034, gold_tip, 24)
    rod("head", (x + direction * 0.0035, y, z), (x + direction * 0.0105, y, z), 0.0092, rubber, 48)
    rod("shell", (x + direction * 0.0040, y, z), (x + direction * 0.0100, y, z), 0.0094, satin_nickel, 48)
    cx = x + direction * 0.007
    return (cx, y + 0.0094 * cable_dir[0], z + 0.0094 * cable_dir[1])


def bezier_cable(points, radius, mat):
    cu = bpy.data.curves.new("cable", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = radius; cu.bevel_resolution = 5
    cu.resolution_u = 24
    sp = cu.splines.new("BEZIER"); sp.bezier_points.add(len(points) - 1)
    for bp, p in zip(sp.bezier_points, points):
        bp.co = p; bp.handle_left_type = bp.handle_right_type = "AUTO"
    o = link(bpy.data.objects.new("cable", cu)); assign(o, mat)
    return o


# --- the board: slats with hook-and-loop, end caps, a power brick underneath ----------------------------------
SLATS = 5
slat_d = 0.031
slat_gap = (BOARD_D - SLATS * slat_d) / (SLATS - 1)
for s in range(SLATS):
    y0 = -BOARD_D / 2 + s * (slat_d + slat_gap)
    box("slat", -BOARD_W / 2, BOARD_W / 2, y0, y0 + slat_d, -0.010, -0.0012, anodized, bevel=0.0015)
    box("loop", -BOARD_W / 2 + 0.004, BOARD_W / 2 - 0.004, y0 + 0.002, y0 + slat_d - 0.002, -0.0013, 0.0, velcro, bevel=0.0004)
for side in (-1, 1):
    x = side * (BOARD_W / 2 + 0.004)
    box("endcap", x - 0.005, x + 0.005, -BOARD_D / 2 - 0.004, BOARD_D / 2 + 0.004, -0.09, 0.003, anodized, bevel=0.002)
    for sy in (-BOARD_D / 2 + 0.02, BOARD_D / 2 - 0.02):
        rod("bolt", (x + side * 0.005, sy, -0.005), (x + side * 0.0062, sy, -0.005), 0.0035, satin_nickel, 6)
box("frontlip", -BOARD_W / 2, BOARD_W / 2, -BOARD_D / 2 - 0.004, -BOARD_D / 2, -0.09, -0.003, anodized, bevel=0.0015)
box("brick", -0.12, 0.08, -0.06, 0.05, -0.045, -0.014, material("brick", (0.03, 0.03, 0.032), rough=0.5), bevel=0.003)
for o in list(bpy.context.scene.objects):
    if o != rig and o.parent is None: on_board(o)

# --- pedals ----------------------------------------------------------------------------------------------------
geoms = []
x = -ROW_W / 2
FRONT = -BOARD_D / 2 + 0.022
for i, pd in enumerate(pedals):
    before = set(bpy.context.scene.objects)
    w, l, h = SIZES[pd["size"]]
    cx = x + w / 2; x += w + GAP
    cy = FRONT + l / 2
    colour, finish = PAINTS[pd["colour"]]
    mat = paint(f"paint{i}", colour, finish)
    light = pd["colour"] in LIGHT
    ink_main = ink(f"ink{i}", (0.015, 0.015, 0.015) if light else (0.80, 0.78, 0.72))
    accent_col = {"black": (0.75, 0.55, 0.20), "white": (0.40, 0.03, 0.03), "silver": (0.02, 0.05, 0.20), "cream": (0.35, 0.05, 0.03),
                  "gold": (0.02, 0.02, 0.02)}.get(pd["colour"], (0.80, 0.78, 0.72))
    ink_accent = ink(f"inka{i}", accent_col, rough=0.45)
    enclosure(f"body{i}", cx, cy, w, l, h, mat)
    top = h + 0.00002
    tw, tl = w - 0.0024, l - 0.0024          # printable top face (inside the draft)

    # knobs and their legends + scales
    legends = pd["legends"]
    n = len(legends)
    big = pd["size"] == "BB"
    kr = 0.0088 if n == 1 else (0.0082 if not big else 0.0092)
    kxs = [0.0] if n == 1 else [-w * (0.26 if big else 0.25), w * (0.26 if big else 0.25)]
    ky = cy + l / 2 - 0.034
    knobs = []
    for kx, legend in zip(kxs, legends):
        kt, ktr, dark = knob(pd["knob"], cx + kx, ky, h, kr)
        knobs.append((cx + kx, ky, kt, ktr, dark))
        text(legend, cx + kx, ky - kr * 1.45 - 0.0035, top, 0.0028, ink_main, font_path("inter"), width=0.026 if n > 1 else 0.04, tracking=0.08)
        for t_ in range(11):
            ang = math.radians(-135 + 27 * t_)
            rr = kr * (1.42 if pd["knob"] == "davies" else 1.22) + 0.0016
            cylinder("tick", cx + kx + rr * math.sin(ang), ky + rr * math.cos(ang), top - 0.00001, top + 0.00002,
                     0.00034 if t_ % 5 else 0.00055, mat=ink_main, verts=10)

    # LED: chrome bezel with a domed red lens (lit in code)
    led = (cx + (0.0 if n != 1 else w * 0.28), cy + l / 2 - 0.0105)
    cylinder("ledbezel", led[0], led[1], h, h + 0.0018, 0.0034, 0.0031, chrome, 40)
    dome("led", led[0], led[1], h + 0.0018, 0.0024, 0.0016, lens, 32)

    # footswitch
    fs = (cx, cy - l / 2 + 0.024)
    footswitch(fs[0], fs[1], h)

    # screen print: title + graphic + maker line
    ty = (ky - kr * 1.45 - 0.0075 + fs[1] + 0.012) / 2
    th = 0.0105 if pd["size"] != "125B" else 0.0115
    g = pd["graphic"]
    if g == "stripe":
        flat_shape("stripe", rect_outline(cx - tw / 2 + 0.0015, ty - th * 0.85, cx + tw / 2 - 0.0015, ty + th * 0.85, 0.0004), top, ink_accent)
        text(pd["title"], cx, ty, top + 0.00004, th, ink(f"inks{i}", colour) if pd["colour"] not in ("black",) else ink_main,
             font_path(pd["font"]), width=tw - 0.010, tracking=0.04)
    else:
        text(pd["title"], cx, ty, top, th, ink_main, font_path(pd["font"]), width=tw - 0.012, tracking=0.03)
    if g == "border":
        m_ = 0.0032
        outer = rect_outline(cx - tw / 2 + m_, cy - tl / 2 + m_, cx + tw / 2 - m_, cy + tl / 2 - m_, 0.003)
        inner = rect_outline(cx - tw / 2 + m_ + 0.0007, cy - tl / 2 + m_ + 0.0007, cx + tw / 2 - m_ - 0.0007, cy + tl / 2 - m_ - 0.0007, 0.0023)
        frame_shape("border", outer, inner, top, ink_accent if pd["colour"] in ("black", "white", "silver", "cream") else ink_main)
    elif g == "ring":
        frame_shape("ring", ring_outline(fs[0], fs[1], 0.0155), ring_outline(fs[0], fs[1], 0.0147), top, ink_main)
    text(pd["maker"], cx, cy - l / 2 + 0.0065, top, 0.0022, ink_main,
         font_path("inter"), width=tw - 0.014, tracking=0.12)

    # jacks: nuts on both sides, plugs in them; DC jack on the back wall
    jy = cy + l / 2 - 0.028
    jz = h * 0.52
    for side in (-1, 1):
        rod("jacknut", (cx + side * (w / 2 - 0.0002), jy, jz), (cx + side * (w / 2 + 0.0014), jy, jz), 0.0058, chrome, 8)
    dcx = cx + w * 0.22
    rod("dcnut", (dcx, cy + l / 2 - 0.0002, h * 0.6), (dcx, cy + l / 2 + 0.0016, h * 0.6), 0.0048, satin_nickel, 24)
    rod("dcplug", (dcx, cy + l / 2 + 0.0016, h * 0.6), (dcx, cy + l / 2 + 0.0185, h * 0.6), 0.0042, rubber, 24)
    pz = h * 0.6
    bezier_cable([(dcx, cy + l / 2 + 0.018, pz), (dcx, cy + l / 2 + 0.03, pz * 0.5), (dcx + 0.004, BOARD_D / 2 - 0.02, 0.0015),
                  (dcx + 0.012, BOARD_D / 2 - 0.006, -0.012)], 0.0015, cable_mats[0])

    geoms.append(dict(cx=cx, cy=cy, w=w, l=l, h=h, led=led, knobs=knobs, jy=jy, jz=jz))
    for o in set(bpy.context.scene.objects) - before:
        if o.parent is None: on_board(o)

# patch cables: pedal i's output (left side) to pedal i-1's input (right side), looping behind over the loop fabric
before = set(bpy.context.scene.objects)
for i in range(1, N):
    gi, gp = geoms[i], geoms[i - 1]
    a_ = plug(gi["cx"] - gi["w"] / 2 - 0.0014, gi["jy"], gi["jz"], -1, (0.85, 0.5))
    b_ = plug(gp["cx"] + gp["w"] / 2 + 0.0014, gp["jy"], gp["jz"], 1, (0.85, 0.5))
    back = max(gi["cy"] + gi["l"] / 2, gp["cy"] + gp["l"] / 2) + 0.012 + random.uniform(0.0, 0.01)
    mid = ((a_[0] + b_[0]) / 2 + random.uniform(-0.004, 0.004), back, 0.0035)
    mat = cable_mats[2 if i % 4 == 0 else 1 if i % 3 == 0 else 0]
    bezier_cable([a_, (a_[0] - 0.001, a_[1] + 0.012, a_[2] * 0.7), (a_[0] - 0.003, back - 0.006, 0.004), mid,
                  (b_[0] + 0.003, back - 0.006, 0.004), (b_[0] + 0.001, b_[1] + 0.012, b_[2] * 0.7), b_], 0.0029, mat)
# input and output leaving the board
for g, d in ((geoms[-1], 1), (geoms[0], -1)):
    s = plug(g["cx"] + d * (g["w"] / 2 + 0.0014), g["jy"], g["jz"], d, (0.85, 0.5))
    bezier_cable([s, (s[0] + d * 0.004, s[1] + 0.014, 0.008), (s[0] + d * 0.02, BOARD_D / 2 - 0.01, 0.003),
                  (BOARD_W / 2 * d + d * 0.03, BOARD_D / 2 + 0.03, -0.03)], 0.003, cable_mats[0])
for o in set(bpy.context.scene.objects) - before:
    if o.parent is None: on_board(o)

tape_x = -BOARD_W / 2 + 0.10
lip = -BOARD_D / 2 - 0.004
tape = box("tape", tape_x - 0.06, tape_x + 0.06, lip - 0.0004, lip, -0.027, -0.006, cloth_tape(), bevel=0.0002)
tape.rotation_euler = (0, math.radians(-1.2), 0)
lab = text(TAPE_LABEL[pack], tape_x - 0.004, lip - 0.00045, -0.0165, 0.0175, marker, font_path("Inkfree.ttf"))
lab.rotation_euler = (math.radians(90), math.radians(-2.0), 0)
for o in (tape, lab):
    o.parent = rig
bpy.context.view_layer.update()
for o in board_objs:
    o.parent = rig
rig.rotation_euler = (SLOPE, 0, 0)
rig.location = (0, 0, 0.042)

# --- the stage floor and a strip of gaffer tape with the board's name in marker -------------------------------
fl = floor(floor_material(), size=6.0, z=0.0)

# --- light ------------------------------------------------------------------------------------------------------
key = spot_light("key", (-0.5, -0.8, 1.25), (0.02, 0.02, 0.03), 300.0, 30.0, blend=0.75, color=(1.0, 0.86, 0.68), radius=0.06)
rim = area_light("rim", (0.15, 0.9, 0.45), (0, 0, 0.03), 0.8, 26.0, (0.55, 0.62, 1.0), size_y=0.12)
fill = area_light("fill", (0.9, -0.6, 0.5), (0, 0, 0.03), 0.6, 4.0, (0.85, 0.88, 1.0))
# a long softbox seen only in reflections, so chrome and clearcoat catch a real highlight
for name, loc, strength in (("softbox", (0.0, -0.45, 0.9), 2.2), ("softbox2", (0.0, 0.5, 0.8), 0.7)):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new(); bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=0.5); bm.to_mesh(me); bm.free()
    sb = link(bpy.data.objects.new(name, me))
    sb.scale = (2.2, 0.35, 1.0)
    sb.location = loc
    look_at(sb, (0, 0, 0.0)); sb.rotation_quaternion = sb.rotation_quaternion @ Matrix.Rotation(math.pi, 4, "X").to_quaternion()
    em = bpy.data.materials.new(name); em.use_nodes = True
    nt = em.node_tree; nt.nodes.remove(nt.nodes["Principled BSDF"])
    e = nt.nodes.new("ShaderNodeEmission"); e.inputs["Strength"].default_value = strength; e.inputs["Color"].default_value = (1.0, 0.95, 0.9, 1)
    nt.links.new(e.outputs[0], nt.nodes["Material Output"].inputs["Surface"])
    assign(sb, em)
    sb.visible_camera = False; sb.visible_diffuse = False; sb.visible_shadow = False; sb.visible_transmission = False

# --- camera: perspective, looking down ~38 degrees from overhead, framed to the board -------------------------
LENS = 70.0
ELEV = math.radians(38.0)
target = Vector((0, 0.0, 0.03))
fov_half = math.atan(18.0 / LENS)
dist = (BOARD_W / 2 + 0.035) / math.tan(fov_half) * 1.0
cam = camera(tuple(target + Vector((0, -math.sin(ELEV), math.cos(ELEV))) * dist), tuple(target), lens=LENS)
cam.data.sensor_fit = "HORIZONTAL"
cam.data.sensor_width = 36.0
cam.data.dof.use_dof = True
cam.data.dof.focus_distance = dist
cam.data.dof.aperture_fstop = 5.6
bpy.context.view_layer.update()

# frame vertically: the board, the cables and the tape, with a little floor around them
def cam_space(p):
    v = cam.matrix_world.inverted() @ Vector(p)
    return v.x / -v.z, v.y / -v.z

R = rig.matrix_world
pts = [R @ Vector((sx * (BOARD_W / 2 + 0.01), sy * (BOARD_D / 2 + 0.006), z)) for sx in (-1, 1) for sy in (-1, 1) for z in (-0.01, 0.05)]
pts += [R @ Vector((sx * BOARD_W / 2, -BOARD_D / 2, -0.034)) for sx in (-1, 1)]
ys = [cam_space(p)[1] for p in pts]
lo, hi = min(ys), max(ys)
margin = 0.035 * (hi - lo)
lo -= margin; hi += margin * 0.6
span = 2 * math.tan(fov_half)
IMG_H = int(round(IMG_W * (hi - lo) / span / 2) * 2)
scene.render.resolution_y = IMG_H
cam.data.shift_y = (lo + hi) / 2 / span
bpy.context.view_layer.update()


def frac(p):
    v = world_to_camera_view(scene, cam, Vector(p))
    return v.x, 1.0 - v.y


lines = [f"count {N}", f"aspect {IMG_H / IMG_W:.6f}"]
for i, g in enumerate(geoms):
    cx, cy, w, l, h = g["cx"], g["cy"], g["w"], g["l"], g["h"]
    corners = [frac(R @ Vector((cx + sx * w / 2, cy + sy * l / 2, z))) for sx in (-1, 1) for sy in (-1, 1) for z in (0.0, h + 0.012)]
    l_, t_ = min(c[0] for c in corners), min(c[1] for c in corners)
    r_, b_ = max(c[0] for c in corners), max(c[1] for c in corners)
    lines.append(f"p{i} {l_:.6f} {t_:.6f} {r_:.6f} {b_:.6f}")
    lx, ly = frac(R @ Vector((g["led"][0], g["led"][1], h + 0.0034)))
    lines.append(f"p{i}_led {lx:.6f} {ly:.6f}")
    # squash of a circle on the top face: its projected height over its projected width
    c0 = Vector((cx, cy, h))
    px = [frac(R @ (c0 + Vector((dx, 0, 0)))) for dx in (-0.01, 0.01)]
    py = [frac(R @ (c0 + Vector((0, dy, 0)))) for dy in (-0.01, 0.01)]
    sq = abs(py[1][1] - py[0][1]) * IMG_H / (abs(px[1][0] - px[0][0]) * IMG_W)
    lines.append(f"p{i}_sq {sq:.6f}")
    for j, (kx, ky, kz, kr, dark) in enumerate(g["knobs"]):
        fx, fy = frac(R @ Vector((kx, ky, kz)))
        ex = frac(R @ Vector((kx + kr, ky, kz)))
        lines.append(f"p{i}_k{j} {fx:.6f} {fy:.6f} {abs(ex[0] - fx):.6f} {1 if dark else 0}")
render(scene, out)
with open(out.replace(".png", "_meta.txt"), "w") as f:
    f.write("\n".join(lines) + "\n")
print("BOARD", pack, IMG_W, IMG_H)

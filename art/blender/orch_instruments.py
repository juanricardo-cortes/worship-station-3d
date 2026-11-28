"""Instruments for the orchestra stage, and their playing motion (imported by orchestra.py).

Each section is a list of objects plus a pose(phase) function, so the scene can be rendered at rest (the hero image)
and then, section by section, lit by its own spot and posed through a few frames of playing.
"""
import math
import bpy, bmesh
from mathutils import Vector, Matrix
from common import *


def wood(name, dark, light):
    m = material(name, dark, rough=0.3, coat=0.8, coat_rough=0.08)
    nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    tex = nt.nodes.new("ShaderNodeTexWave"); tex.inputs["Scale"].default_value = 14.0; tex.inputs["Distortion"].default_value = 4.0
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (*dark, 1); ramp.color_ramp.elements[1].color = (*light, 1)
    nt.links.new(tex.outputs["Fac"], ramp.inputs["Fac"]); nt.links.new(ramp.outputs["Color"], p.inputs["Base Color"])
    return m


def init():
    """Creates the materials (after the scene has been reset)."""
    global VARNISH, BASSWOOD, MAPLE, EBONY, STRING, HAIR, STICK, BRASS, SILVER, BRONZE, FELT, SHELL, SKIN, BLACK
    VARNISH = wood("varnish", (0.16, 0.045, 0.012), (0.34, 0.11, 0.03))
    BASSWOOD = wood("basswood", (0.10, 0.03, 0.01), (0.22, 0.07, 0.02))
    MAPLE = material("maple", (0.55, 0.40, 0.22), rough=0.45)
    EBONY = material("ebony_i", (0.01, 0.01, 0.01), rough=0.3, coat=0.4)
    STRING = material("string_i", (0.75, 0.72, 0.68), rough=0.25, metal=1.0)
    HAIR = material("hair", (0.85, 0.82, 0.74), rough=0.6)
    STICK = material("stick", (0.08, 0.025, 0.01), rough=0.35, coat=0.5)
    BRASS = material("brass_i", (0.95, 0.70, 0.32), rough=0.16, metal=1.0, coat=0.6, coat_rough=0.05)
    SILVER = material("silver_i", (0.85, 0.85, 0.86), rough=0.15, metal=1.0)
    BRONZE = material("bronze", (0.80, 0.52, 0.22), rough=0.22, metal=1.0)
    FELT = material("felt_i", (0.75, 0.70, 0.62), rough=0.9)
    SHELL = material("shell", (0.18, 0.015, 0.02), rough=0.3, coat=0.8, coat_rough=0.05)
    SKIN = material("skin", (0.80, 0.77, 0.68), rough=0.55)
    BLACK = material("black_i", (0.012, 0.012, 0.013), rough=0.45)


def group(objs, matrix):
    """Parents objs to a new empty placed at matrix; returns the empty."""
    e = link(bpy.data.objects.new("grp", None))
    for o in objs:
        o.parent = e
    e.matrix_world = matrix
    return e


def lathe(name, profile, mat, segs=48, axis="Z"):
    """Revolves a list of (radius, height) around the axis."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rings = []
    for r, h in profile:
        ring = []
        for k in range(segs):
            a = 2 * math.pi * k / segs
            co = (r * math.cos(a), r * math.sin(a), h)
            if axis == "X": co = (h, r * math.cos(a), r * math.sin(a))
            ring.append(bm.verts.new(co))
        rings.append(ring)
    for r0, r1 in zip(rings, rings[1:]):
        for k in range(segs):
            bm.faces.new((r0[k], r0[(k + 1) % segs], r1[(k + 1) % segs], r1[k]))
    bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new(name, me))
    for p in o.data.polygons: p.use_smooth = True
    sol = o.modifiers.new("solid", "SOLIDIFY"); sol.thickness = 0.002
    assign(o, mat)
    return o


def tube(name, points, r, mat):
    cu = bpy.data.curves.new(name, "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = r; cu.bevel_resolution = 4
    sp = cu.splines.new("BEZIER"); sp.bezier_points.add(len(points) - 1)
    for bp, p in zip(sp.bezier_points, points):
        bp.co = p; bp.handle_left_type = bp.handle_right_type = "AUTO"
    o = link(bpy.data.objects.new(name, cu)); assign(o, mat)
    return o


def bell_profile(length, r0, r1, n=14, flare=4.0):
    return [(r0 + (r1 - r0) * (t / n) ** flare, length * t / n) for t in range(n + 1)]


# --- strings -----------------------------------------------------------------------------------------------------
def cello_outline(scale):
    half = [(0.0, 0.0), (0.16, 0.02), (0.22, 0.12), (0.215, 0.24), (0.13, 0.36), (0.115, 0.42), (0.16, 0.52),
            (0.17, 0.62), (0.12, 0.72), (0.0, 0.76)]
    right = catmull(half, per=6)
    left = [(-x, y) for x, y in reversed(right[1:-1])]
    pts = right + left
    return [(x * scale, y * scale) for x, y in pts]


def bowed(x, y, facing, scale=1.0, lean=14.0, body=None):
    """A cello (scale 1) or double bass (scale ~1.45) standing on its endpin, leaning back, with a bow on the strings.
    Returns (objects, bow, bow rest matrix in its group, bow axis)."""
    body = body or VARNISH
    s = scale
    th = 0.12 * s
    objs = [prism("body", cello_outline(s), 0.0, th, body, bevel=0.018 * s)]
    objs.append(box("board", -0.022 * s, 0.022 * s, 0.42 * s, 1.05 * s, th + 0.008, th + 0.022, EBONY, bevel=0.003))
    objs.append(box("neck", -0.02 * s, 0.02 * s, 0.74 * s, 1.02 * s, th * 0.4, th + 0.008, body, bevel=0.006))
    objs.append(box("pegbox", -0.018 * s, 0.018 * s, 1.02 * s, 1.13 * s, th * 0.5, th + 0.02, body, bevel=0.006))
    sc = cylinder("scroll", 0, 0, -0.018 * s, 0.018 * s, 0.03 * s, mat=body, verts=24)
    sc.rotation_euler = (0, math.radians(90), 0); sc.location = (0, 1.15 * s, th * 0.8)
    objs.append(sc)
    objs.append(box("bridge", -0.05 * s, 0.05 * s, 0.30 * s, 0.31 * s, th, th + 0.022, MAPLE, bevel=0.002))
    objs.append(box("tail", -0.028 * s, 0.028 * s, 0.07 * s, 0.25 * s, th, th + 0.014, EBONY, bevel=0.004))
    for k, dx in enumerate((-0.018, -0.006, 0.006, 0.018)):
        objs.append(rod("str", (dx * s, 0.22 * s, th + 0.016), (dx * 0.8 * s, 1.08 * s, th + 0.024), 0.0009 * s * (1.4 - k * 0.15), STRING, 6))
    objs.append(rod("endpin", (0, 0.0, th * 0.5), (0, -0.30 * s, th * 0.5), 0.004, SILVER, 8))
    # bow: stick + hair across the strings between bridge and fingerboard
    L = 0.72 * (1.0 if s < 1.2 else 0.9)
    stick = rod("stick", (-L / 2, 0, 0.012), (L / 2, 0, 0.012), 0.0045, STICK, 8)
    hair = box("hair", -L / 2 + 0.03, L / 2 - 0.01, -0.006, 0.006, -0.001, 0.002, HAIR)
    frog = box("frog", -L / 2 - 0.01, -L / 2 + 0.035, -0.008, 0.008, -0.004, 0.014, EBONY, bevel=0.002)
    bow = group([stick, hair, frog], Matrix.Identity(4))
    bow_rest = Matrix.Translation((0.0, 0.38 * s, th + 0.028)) @ Matrix.Rotation(math.radians(-8), 4, "Z")
    bow.matrix_world = bow_rest
    objs.append(bow)
    # stand it up: body plane -> facing the conductor, length up, endpin tip on the floor
    m = (Matrix.Translation((x, y, 0.0)) @ Matrix.Rotation(facing, 4, "Z") @ Matrix.Rotation(math.radians(-lean), 4, "X")
         @ Matrix.Translation((0, 0, 0.30 * s)) @ Matrix.Rotation(math.radians(90), 4, "X") @ Matrix.Translation((0, 0, -th * 0.5)))
    g = group(objs, m)
    return g, bow, bow_rest


def violin_on_seat(x, y, facing):
    """A violin resting on its chair seat (the strings section's front desks)."""
    v = 0.36 / 0.76
    objs = [prism("vbody", cello_outline(v), 0.0, 0.04, VARNISH, bevel=0.008)]
    objs.append(box("vboard", -0.012, 0.012, 0.2, 0.52, 0.045, 0.052, EBONY))
    objs.append(box("vneck", -0.01, 0.01, 0.34, 0.55, 0.01, 0.045, VARNISH))
    m = Matrix.Translation((x, y, 0.485)) @ Matrix.Rotation(facing + 0.4, 4, "Z") @ Matrix.Translation((0, -0.22, 0))
    return group(objs, m)


# --- brass -------------------------------------------------------------------------------------------------------
def trombone(x, y, z, facing):
    """Held in playing position (pointing at the conductor). Returns (group, slide group, slide rest matrix)."""
    objs = [lathe("tbell", bell_profile(0.62, 0.007, 0.105, flare=5.0), BRASS, axis="X")]
    objs[0].location = (-0.22, 0.07, 0.0)
    objs.append(tube("tbback", [(-0.22, 0.07, 0.0), (-0.42, 0.06, 0.0), (-0.48, 0.0, 0.0), (-0.42, -0.06, 0.0), (-0.18, -0.07, 0.0)], 0.007, BRASS))
    objs.append(rod("brace", (-0.05, 0.07, 0.0), (-0.05, -0.07, 0.0), 0.004, BRASS, 8))
    objs.append(rod("inner", (-0.18, -0.07, 0.0), (0.18, -0.07, 0.0), 0.0075, SILVER, 12))
    objs.append(rod("inner2", (-0.18, -0.07, -0.08), (0.18, -0.07, -0.08), 0.0075, SILVER, 12))
    objs.append(lathe("mouth", [(0.004, 0.0), (0.006, 0.03), (0.013, 0.06), (0.012, 0.07)], SILVER, segs=24, axis="X"))
    objs[-1].location = (-0.27, -0.07, -0.08); objs[-1].rotation_euler = (0, 0, math.pi)
    # the outer slide: two tubes and the U-bend, slides along +x
    s1 = rod("outer", (0.0, -0.07, 0.0), (0.62, -0.07, 0.0), 0.0095, BRASS, 16)
    s2 = rod("outer2", (0.0, -0.07, -0.08), (0.62, -0.07, -0.08), 0.0095, BRASS, 16)
    s3 = tube("crook", [(0.62, -0.07, 0.0), (0.66, -0.07, -0.02), (0.67, -0.07, -0.04), (0.66, -0.07, -0.06), (0.62, -0.07, -0.08)], 0.0095, BRASS)
    s4 = rod("sbrace", (0.08, -0.07, 0.0), (0.08, -0.07, -0.08), 0.004, BRASS, 8)
    slide = group([s1, s2, s3, s4], Matrix.Identity(4))
    objs.append(slide)
    m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(facing - math.pi / 2, 4, "Z") @ Matrix.Rotation(math.radians(-8), 4, "Y")
    g = group(objs, m)
    return g, slide


def trumpet(x, y, z, facing):
    objs = [lathe("bell", bell_profile(0.28, 0.006, 0.062, flare=4.5), BRASS, axis="X")]
    objs[0].location = (0.05, 0.0, 0.0)
    objs.append(tube("wrap", [(0.05, 0.0, 0.0), (-0.12, 0.0, 0.0), (-0.17, 0.0, -0.035), (-0.12, 0.0, -0.07), (0.12, 0.0, -0.07),
                              (0.16, 0.0, -0.04), (0.12, 0.0, -0.02), (-0.06, 0.0, -0.02)], 0.0055, BRASS))
    for k in range(3):
        objs.append(cylinder("valve", -0.02 + k * 0.026, 0.0, -0.085, -0.005, 0.009, mat=SILVER, verts=20))
        objs.append(cylinder("cap", -0.02 + k * 0.026, 0.0, -0.005, 0.012, 0.006, mat=SILVER, verts=16))
    objs.append(rod("lead", (-0.06, 0.0, -0.02), (-0.2, 0.0, -0.02), 0.005, BRASS, 10))
    m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(facing - math.pi / 2, 4, "Z") @ Matrix.Rotation(math.radians(-6), 4, "Y")
    return group(objs, m)


# --- percussion --------------------------------------------------------------------------------------------------
def mallet(head_mat=None, length=0.36, r=0.022):
    head_mat = head_mat or FELT
    shaft = rod("shaft", (0, 0, 0), (length, 0, 0), 0.006, STICK, 8)
    ball = bpy.data.meshes.new("ball"); bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=20, v_segments=12, radius=r); bm.to_mesh(ball); bm.free()
    b = link(bpy.data.objects.new("ball", ball)); b.location = (length, 0, 0); assign(b, head_mat)
    for p in b.data.polygons: p.use_smooth = True
    return group([shaft, b], Matrix.Identity(4))


def cymbal_on_stand(x, y, z0):
    objs = [rod("cstem", (0, 0, 0.0), (0, 0, 1.2), 0.011, SILVER, 12)]
    for k in range(3):
        a = k * 2.094
        objs.append(rod("cleg", (0, 0, 0.3), (0.3 * math.cos(a), 0.3 * math.sin(a), 0.0), 0.009, SILVER, 8))
    cym = lathe("cym", [(0.012, 0.03), (0.06, 0.022), (0.08, 0.012), (0.27, 0.0)], BRONZE, segs=64)
    tilt = group([cym], Matrix.Translation((0, 0, 1.22)))
    objs.append(tilt)
    group(objs, Matrix.Translation((x, y, z0)))
    return tilt


def bass_drum(x, y, z0):
    objs = []
    shell = cylinder("bshell", 0, 0, -0.22, 0.22, 0.45, mat=SHELL, verts=64); shell.rotation_euler = (0, math.radians(90), 0); objs.append(shell)
    for sx in (-1, 1):
        h = cylinder("bhead", 0, 0, -0.004, 0.004, 0.452, mat=SKIN, verts=64); h.rotation_euler = (0, math.radians(90), 0)
        h.location = (sx * 0.222, 0, 0); objs.append(h)
        rim = cylinder("brim", 0, 0, -0.012, 0.012, 0.465, mat=SILVER, verts=64); rim.rotation_euler = (0, math.radians(90), 0)
        rim.location = (sx * 0.232, 0, 0); objs.append(rim)
    for sx in (-0.3, 0.3):
        objs.append(rod("bframe", (sx, -0.25, -0.55), (sx * 0.7, 0, 0.0), 0.012, BLACK, 8))
        objs.append(rod("bframe", (sx, 0.25, -0.55), (sx * 0.7, 0, 0.0), 0.012, BLACK, 8))
    group(objs, Matrix.Translation((x, y, z0 + 0.56)) @ Matrix.Rotation(math.radians(25), 4, "Z"))
    return Vector((x, y, z0 + 0.56))

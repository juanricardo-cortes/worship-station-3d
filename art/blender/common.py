"""Shared Blender helpers for the Worship Station 3D renders (scene setup, materials, simple modelling).

Run the scene scripts with:  blender -b -P art/blender/<scene>.py -- <output.png> [preview]
"""
import math, sys
import bpy, bmesh
from mathutils import Vector, Matrix


def args():
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = a[0] if a else "/tmp/render.png"
    preview = len(a) > 1 and a[1] == "preview"
    return out, preview


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    return bpy.context.scene


def setup_render(scene, w, h, samples=256, preview=False, transparent=False):
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "CUDA"):
        try:
            prefs.compute_device_type = kind
            prefs.get_devices()
            if any(d.type == kind for d in prefs.devices):
                for d in prefs.devices:
                    d.use = d.type == kind
                scene.cycles.device = "GPU"
                break
        except Exception:
            continue
    scene.cycles.samples = 32 if preview else samples
    scene.cycles.use_denoising = True
    scene.render.resolution_x = w
    scene.render.resolution_y = h
    scene.render.resolution_percentage = 50 if preview else 100
    scene.render.film_transparent = transparent
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    try:
        scene.view_settings.view_transform = "AgX"
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass
    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.0, 0.0, 0.0, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.0


def render(scene, out):
    scene.render.filepath = out
    bpy.ops.render.render(write_still=True)


# --- materials ---------------------------------------------------------------------------------------------
def material(name, color, rough=0.5, metal=0.0, coat=0.0, coat_rough=0.03, emission=None, strength=0.0, aniso=0.0, ior_level=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metal
    if coat > 0:
        p.inputs["Coat Weight"].default_value = coat
        p.inputs["Coat Roughness"].default_value = coat_rough
    if aniso > 0:
        p.inputs["Anisotropic"].default_value = aniso
    if ior_level is not None:
        p.inputs["Specular IOR Level"].default_value = ior_level
    if emission is not None:
        p.inputs["Emission Color"].default_value = (*emission, 1)
        p.inputs["Emission Strength"].default_value = strength
    return m


def assign(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    return obj


# --- modelling ---------------------------------------------------------------------------------------------
def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def box(name, x0, x1, y0, y1, z0, z1, mat=None, bevel=0.0, segments=3):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bm.to_mesh(me)
    bm.free()
    obj = link(bpy.data.objects.new(name, me))
    obj.scale = ((x1 - x0), (y1 - y0), (z1 - z0))
    obj.location = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
    bpy.context.view_layer.update()
    apply_scale(obj)
    if bevel > 0:
        mod = obj.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = segments
        mod.limit_method = "ANGLE"
    smooth(obj)
    if mat: assign(obj, mat)
    return obj


def apply_scale(obj):
    obj.data.transform(Matrix.Diagonal((*obj.scale, 1.0)))
    obj.scale = (1, 1, 1)


def smooth(obj):
    for p in obj.data.polygons:
        p.use_smooth = True
    try:
        obj.data.set_sharp_from_angle(angle=math.radians(35))
    except Exception:
        pass


def cylinder(name, x, y, z0, z1, r0, r1=None, mat=None, verts=48):
    r1 = r0 if r1 is None else r1
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=verts, radius1=r0, radius2=r1, depth=z1 - z0)
    bm.to_mesh(me)
    bm.free()
    obj = link(bpy.data.objects.new(name, me))
    obj.location = (x, y, (z0 + z1) / 2)
    for p in obj.data.polygons:
        p.use_smooth = len(p.vertices) == 4
    if mat: assign(obj, mat)
    return obj


def rod(name, a, b, r, mat=None, verts=16):
    a, b = Vector(a), Vector(b)
    d = b - a
    obj = cylinder(name, 0, 0, 0, d.length, r, r, mat, verts)
    obj.location = (a + b) / 2
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    return obj


def prism(name, outline, z0, z1, mat=None, bevel=0.0):
    """Extrudes a closed 2D outline (list of (x, y)) from z0 to z1."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    vs = [bm.verts.new((x, y, z0)) for x, y in outline]
    face = bm.faces.new(vs)
    bmesh.ops.recalc_face_normals(bm, faces=[face])
    if face.normal.z > 0:
        face.normal_flip()
    ext = bmesh.ops.extrude_face_region(bm, geom=[face])
    top = [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, verts=top, vec=(0, 0, z1 - z0))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    obj = link(bpy.data.objects.new(name, me))
    if bevel > 0:
        mod = obj.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 4
        mod.limit_method = "ANGLE"
    smooth(obj)
    if mat: assign(obj, mat)
    return obj


def catmull(points, per=12, closed=False):
    pts = [Vector(p) for p in points]
    out = []
    n = len(pts)
    rng = range(n) if closed else range(n - 1)
    for i in rng:
        p0 = pts[(i - 1) % n] if (closed or i > 0) else pts[i]
        p1, p2 = pts[i], pts[(i + 1) % n]
        p3 = pts[(i + 2) % n] if (closed or i + 2 < n) else pts[(i + 1) % n]
        for s in range(per):
            t = s / per
            t2, t3 = t * t, t * t * t
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3))
    if not closed:
        out.append(pts[-1])
    return [(v.x, v.y) for v in out]


def offset_outline(outline, d):
    """Moves every point of a closed CCW outline inwards by d (simple miter offset)."""
    n = len(outline)
    res = []
    for i in range(n):
        p0, p1, p2 = Vector(outline[i - 1]), Vector(outline[i]), Vector(outline[(i + 1) % n])
        e0 = (p1 - p0).normalized(); e1 = (p2 - p1).normalized()
        n0 = Vector((-e0.y, e0.x)); n1 = Vector((-e1.y, e1.x))
        nm = (n0 + n1)
        nm = nm.normalized() if nm.length > 1e-6 else n0
        res.append(tuple(p1 + nm * d / max(0.3, nm.dot(n0))))
    return res


# --- lights / camera ---------------------------------------------------------------------------------------
def area_light(name, loc, target, size, power, color=(1, 1, 1), size_y=None):
    ld = bpy.data.lights.new(name, "AREA")
    ld.energy = power
    ld.color = color
    if size_y is not None:
        ld.shape = "RECTANGLE"
        ld.size = size
        ld.size_y = size_y
    else:
        ld.size = size
    obj = link(bpy.data.objects.new(name, ld))
    obj.location = loc
    look_at(obj, target)
    return obj


def spot_light(name, loc, target, power, angle_deg, blend=0.6, color=(1, 1, 1), radius=0.2):
    ld = bpy.data.lights.new(name, "SPOT")
    ld.energy = power
    ld.color = color
    ld.spot_size = math.radians(angle_deg)
    ld.spot_blend = blend
    ld.shadow_soft_size = radius
    obj = link(bpy.data.objects.new(name, ld))
    obj.location = loc
    look_at(obj, target)
    return obj


def look_at(obj, target):
    d = Vector(target) - obj.location
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = d.to_track_quat("-Z", "Y")


def camera(loc, target, lens=50, ortho_scale=None, shift_x=0.0, shift_y=0.0):
    cd = bpy.data.cameras.new("Camera")
    if ortho_scale:
        cd.type = "ORTHO"
        cd.ortho_scale = ortho_scale
    else:
        cd.lens = lens
    cd.shift_x = shift_x
    cd.shift_y = shift_y
    obj = link(bpy.data.objects.new("Camera", cd))
    obj.location = loc
    look_at(obj, target)
    bpy.context.scene.camera = obj
    return obj


def floor(mat, size=40.0, z=0.0):
    me = bpy.data.meshes.new("floor")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=size / 2)
    bm.to_mesh(me)
    bm.free()
    obj = link(bpy.data.objects.new("floor", me))
    obj.location.z = z
    assign(obj, mat)
    return obj

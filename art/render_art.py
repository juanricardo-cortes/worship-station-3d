"""Ray-marched 3D renders of the hardware (knobs, fader caps) for the Worship Station 3D look.

Writes PNGs to art/out/ and the C++ header worship-keys/Source/RenderedArt.h (PNG bytes + geometry
constants the code needs to draw the pointer / light ring in the same perspective).

    python art/render_art.py

Camera: orthographic, tilted THETA from straight down so the near side of each part shows.
World units: knob radius = 1, panel at z = 0, z up, y away from the viewer.
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "art", "out")
os.makedirs(OUT, exist_ok=True)

THETA = math.radians(24.0)
D = np.array([0.0, math.sin(THETA), -math.cos(THETA)])       # view ray direction
UP = np.array([0.0, math.cos(THETA), math.sin(THETA)])       # screen up
RIGHT = np.array([1.0, 0.0, 0.0])
SQUASH = math.cos(THETA)                                     # a horizontal circle shows as an ellipse this flat
LIFT = math.sin(THETA)                                       # height z shows as z * LIFT up the screen


def norm(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


# --- studio environment: a big soft key box top-left, a strip light on the right, a dim ceiling ---------
def softbox(dirs, centre, size, softness, power):
    c = centre / np.linalg.norm(centre)
    # local frame around the box centre
    a = np.cross(c, [0, 0, 1.0]);
    a = a / np.linalg.norm(a) if np.linalg.norm(a) > 1e-6 else np.array([1.0, 0, 0])
    b = np.cross(a, c)
    x = dirs @ a
    y = dirs @ b
    front = dirs @ c
    sx, sy = size
    fx = np.clip((sx - np.abs(x)) / softness + 0.5, 0, 1)
    fy = np.clip((sy - np.abs(y)) / softness + 0.5, 0, 1)
    return power * fx * fy * (front > 0)


def env(dirs):
    up = dirs[..., 2]
    sky = 0.05 + 0.10 * np.clip(up, 0, 1) ** 0.7
    below = np.where(up < 0, 0.045 + 0.03 * np.clip(-dirs[..., 0], 0, 1), 0.0)   # the panel, a bit brighter toward the key light
    key = softbox(dirs, np.array([-0.45, 0.55, 0.70]), (0.38, 0.30), 0.10, 2.4)
    strip = softbox(dirs, np.array([0.85, 0.10, 0.45]), (0.06, 0.40), 0.06, 1.1)
    rim = softbox(dirs, np.array([0.0, 0.95, 0.30]), (0.55, 0.05), 0.08, 0.6)   # thin light behind the gear
    front = softbox(dirs, np.array([-0.15, -0.85, 0.35]), (0.70, 0.16), 0.12, 0.55)   # low fill from the player's side
    l = np.where(up < 0, below, sky) + key + strip + rim + front
    return l[..., None] * np.array([1.0, 1.0, 1.02])                # very slightly cool studio


def glossy(R, n, t, spread_t, spread_b, samples=28, seed=0):
    """Average the environment over a lobe around R, stretched along tangent t (brushed metal)."""
    rng = np.random.default_rng(seed)
    b = norm(np.cross(n, t))
    acc = np.zeros(R.shape)
    for i in range(samples):
        jt, jb = rng.normal(0, 1, 2)
        d = norm(R + t * (jt * spread_t) + b * (jb * spread_b))
        acc += env(d)
    return acc / samples


# --- geometry helpers ----------------------------------------------------------------------------------
def poly_sdf(p, verts):
    """Signed distance from points p (N,2) to a closed polygon (exact, vectorised)."""
    v = np.asarray(verts, float)
    d = np.sum((p - v[0]) ** 2, axis=1)
    s = np.ones(len(p))
    j = len(v) - 1
    for i in range(len(v)):
        e = v[j] - v[i]
        w = p - v[i]
        h = np.clip((w @ e) / (e @ e), 0, 1)
        bvec = w - np.outer(h, e)
        d = np.minimum(d, np.sum(bvec ** 2, axis=1))
        c1 = p[:, 1] >= v[i][1]
        c2 = p[:, 1] < v[j][1]
        c3 = e[0] * w[:, 1] > e[1] * w[:, 0]
        flip = (c1 & c2 & c3) | (~c1 & ~c2 & ~c3)
        s = np.where(flip, -s, s)
        j = i
    return s * np.sqrt(d)


def march(sdf, origins, dirs, steps=160, eps=1e-4, tmax=8.0):
    t = np.zeros(len(origins))
    hit = np.zeros(len(origins), bool)
    alive = np.ones(len(origins), bool)
    for _ in range(steps):
        idx = np.nonzero(alive)[0]
        if len(idx) == 0:
            break
        p = origins[idx] + dirs[idx] * t[idx, None]
        d = sdf(p)
        h = d < eps
        hit[idx[h]] = True
        alive[idx[h]] = False
        t[idx] += np.where(h, 0, np.maximum(d * 0.9, eps))
        far = t[idx] > tmax
        alive[idx[far]] = False
    return t, hit


def normals(sdf, p, e=6e-4):
    ex = np.array([e, 0, 0]); ey = np.array([0, e, 0]); ez = np.array([0, 0, e])
    n = np.stack([sdf(p + ex) - sdf(p - ex), sdf(p + ey) - sdf(p - ey), sdf(p + ez) - sdf(p - ez)], axis=1)
    return norm(n)


def gaussian_shadow(img_alpha, sigma_px):
    im = Image.fromarray((np.clip(img_alpha, 0, 1) * 255).astype(np.uint8))
    im = im.filter(ImageFilter.GaussianBlur(sigma_px))
    return np.asarray(im).astype(float) / 255.0


def frame(size, half, centre_v):
    """Pixel grid -> ray origins. half = half-width of the view in world units."""
    ys, xs = np.mgrid[0:size, 0:size]
    u = (xs + 0.5) / size * 2 - 1
    v = 1 - (ys + 0.5) / size * 2
    u = u * half
    v = v * half + centre_v
    o = u.reshape(-1, 1) * RIGHT + v.reshape(-1, 1) * UP - D * 5.0
    return o, np.broadcast_to(D, o.shape).copy()


def edge_fade(S, margin=0.08):
    """Fades a shadow to nothing at the image border so it never shows a hard edge."""
    a = np.linspace(0, 1, S)
    w = np.clip(np.minimum(a, 1 - a) / margin, 0, 1)
    w = w * w * (3 - 2 * w)
    return np.outer(w, w).reshape(-1)


def tonemap(c):
    c = c / (1.0 + 0.22 * c)                 # gentle shoulder so highlights don't clip flat
    return np.clip(c, 0, 1) ** (1 / 2.2)


def ground_hits(o, d):
    t = -o[:, 2] / d[:, 2]
    return o + d * t[:, None]


# --- the knob ------------------------------------------------------------------------------------------
KNOB_H = 0.66          # top face height
KNOB_TOP_R = 0.90      # radius of the flat top face
KNOB_PROFILE = [       # (r, z) half-section, counter-clockwise, closed along the axis
    (0.0, 0.0), (0.985, 0.0), (1.0, 0.015), (1.0, 0.565), (0.975, 0.60),
    (KNOB_TOP_R, KNOB_H - 0.006), (0.30, KNOB_H), (0.27, KNOB_H - 0.012), (0.0, KNOB_H - 0.012),
]


def knob_sdf(p):
    r = np.sqrt(p[:, 0] ** 2 + p[:, 1] ** 2)
    q = np.stack([r, p[:, 2]], axis=1)
    # mirror the section across the axis so the polygon is closed
    verts = [(-x, z) for (x, z) in reversed(KNOB_PROFILE[1:-1])] + KNOB_PROFILE[1:-1]
    return poly_sdf(q, verts)


def render_knob(name, size, albedo, black=False, ss=2):
    S = size * ss
    half = 1.55
    centre_v = 0.12
    o, d = frame(S, half, centre_v)
    t, hit = march(knob_sdf, o, d)
    p = o + d * t[:, None]
    n = normals(knob_sdf, p)

    r = np.sqrt(p[:, 0] ** 2 + p[:, 1] ** 2) + 1e-9
    phi = np.arctan2(p[:, 1], p[:, 0])
    radial = np.stack([p[:, 0] / r, p[:, 1] / r, np.zeros_like(r)], axis=1)
    circ = np.stack([-p[:, 1] / r, p[:, 0] / r, np.zeros_like(r)], axis=1)

    top = (p[:, 2] > KNOB_H - 0.02) & (r < KNOB_TOP_R - 0.005)
    side = (p[:, 2] > 0.03) & (p[:, 2] < 0.56) & (r > 0.97)
    chamfer = ~top & ~side & (p[:, 2] > 0.55)

    # knurled grip: fine vertical ridges bend the side normal around the circumference
    ridges = 120
    k = np.sin(phi * ridges)
    k = np.sign(k) * np.abs(k) ** 0.5
    n = np.where(side[:, None], norm(n + circ * (0.55 * k)[:, None]), n)

    R = d - 2 * np.sum(d * n, axis=1, keepdims=True) * n
    col = np.zeros((len(p), 3))
    alb = np.asarray(albedo)

    # spun / brushed top: the reflection is smeared around the circle (anisotropic)
    rng = np.random.default_rng(3)
    rings = np.interp(r * 900, np.arange(0, 1200), rng.normal(0, 1, 1200))
    if top.any():
        g = glossy(R[top], n[top], circ[top], 0.42 if not black else 0.30, 0.02, samples=40, seed=1)
        col[top] = g * alb * (1 + 0.035 * rings[top, None])
    if side.any():
        g = glossy(R[side], n[side], np.tile([0, 0, 1.0], (side.sum(), 1)), 0.05, 0.10, samples=24, seed=2)
        # satin knurl also scatters some light diffusely, so it reads even facing away from the key light
        lf = norm(np.array([-0.15, -0.85, 0.35])); lk = norm(np.array([-0.45, 0.55, 0.70]))
        dif = 0.30 * np.clip(n[side] @ lf, 0, 1) + 0.25 * np.clip(n[side] @ lk, 0, 1)
        col[side] = g * alb * 0.85 + (dif[:, None] * (alb * 0.6 + 0.08))
    if chamfer.any():
        g = glossy(R[chamfer], n[chamfer], circ[chamfer], 0.08, 0.01, samples=24, seed=4)
        col[chamfer] = g * (alb * 1.08 if not black else np.array([0.55, 0.55, 0.58]) * 0.6)   # diamond-cut edge shows bare metal

    # Fresnel lift at grazing angles, and a little occlusion at the base
    fres = (1 - np.clip(-np.sum(d * n, axis=1), 0, 1)) ** 5
    col += (fres * 0.25)[:, None] * env(R) * 0.3
    ao = np.clip(p[:, 2] / 0.12, 0.35, 1.0)
    col *= ao[:, None]

    rgb = tonemap(col)
    alpha = hit.astype(float)

    # ground shadow: a soft cast shadow (light from top-left) plus a tight contact shadow
    gp = ground_hits(o, d)
    disk = lambda ox, oy, rr: ((gp[:, 0] - ox) ** 2 + (gp[:, 1] - oy) ** 2 < rr ** 2).astype(float)
    px_per_unit = S / (2 * half)
    cast = gaussian_shadow(disk(0.20, -0.30, 1.0).reshape(S, S), 0.17 * px_per_unit).reshape(-1) * 0.55
    contact = gaussian_shadow(disk(0.02, -0.04, 1.0).reshape(S, S), 0.05 * px_per_unit).reshape(-1) * 0.75
    shadow = (1 - (1 - cast) * (1 - contact)) * edge_fade(S)

    out_rgb = rgb * alpha[:, None]
    out_a = alpha + (1 - alpha) * shadow
    out = np.concatenate([np.where(out_a[:, None] > 0, out_rgb / np.maximum(out_a[:, None], 1e-6), 0), out_a[:, None]], axis=1)
    img = Image.fromarray((np.clip(out, 0, 1).reshape(S, S, 4) * 255).astype(np.uint8))
    img = img.resize((size, size), Image.LANCZOS)
    path = os.path.join(OUT, name + ".png")
    img.save(path, optimize=True)

    # geometry the code needs: top-face centre and radius in fractions of the image size
    cy_world = KNOB_H * LIFT                       # top face centre on screen (v up)
    meta = {
        "cx": 0.5,
        "cy": 0.5 - (cy_world - centre_v) / (2 * half),
        "topR": KNOB_TOP_R / (2 * half),
        "bodyR": 1.0 / (2 * half),
        "baseCy": 0.5 - (0 - centre_v) / (2 * half),
        "squash": SQUASH,
    }
    return path, meta


# --- fader cap -----------------------------------------------------------------------------------------
CAP_W, CAP_L, CAP_H = 1.0, 0.62, 0.42


def cap_sdf(p):
    # rounded box
    q = np.abs(p - np.array([0, 0, CAP_H / 2])) - np.array([CAP_W / 2 - 0.06, CAP_L / 2 - 0.06, CAP_H / 2 - 0.06])
    box = np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(np.max(q, axis=1), 0) - 0.06
    # finger dip across the top (a cylinder along x)
    cyl = np.sqrt(p[:, 1] ** 2 + (p[:, 2] - (CAP_H + 0.62)) ** 2) - 0.68
    return np.maximum(box, -cyl)


def render_cap(name, w, h, albedo, ss=2):
    S = max(w, h) * ss
    half = 0.72
    centre_v = 0.06
    o, d = frame(S, half, centre_v)
    t, hit = march(cap_sdf, o, d, steps=200)
    p = o + d * t[:, None]
    n = normals(cap_sdf, p)
    R = d - 2 * np.sum(d * n, axis=1, keepdims=True) * n
    alb = np.asarray(albedo)
    g = glossy(R, n, np.tile([1.0, 0, 0], (len(p), 1)), 0.30, 0.03, samples=32, seed=7)   # brushed across
    lf = norm(np.array([-0.15, -0.85, 0.35])); lk = norm(np.array([-0.45, 0.55, 0.70]))
    dif = 0.22 * np.clip(n @ lf, 0, 1) + 0.18 * np.clip(n @ lk, 0, 1)
    col = g * alb + dif[:, None] * (alb * 0.5 + 0.05)
    # engraved white index line across the dip
    line = (np.abs(p[:, 1]) < 0.022) & (p[:, 2] > CAP_H - 0.08) & (np.abs(p[:, 0]) < CAP_W / 2 - 0.08)
    col[line] = np.array([0.95, 0.95, 0.95]) * (0.55 + 0.45 * np.clip(n[line, 2], 0, 1))[:, None] * 1.4
    ao = np.clip(p[:, 2] / 0.08, 0.4, 1.0)
    col *= ao[:, None]
    rgb = tonemap(col)
    alpha = hit.astype(float)

    gp = ground_hits(o, d)
    px_per_unit = S / (2 * half)
    rect = lambda ox, oy, ex: ((np.abs(gp[:, 0] - ox) < CAP_W / 2 + ex) & (np.abs(gp[:, 1] - oy) < CAP_L / 2 + ex)).astype(float)
    cast = gaussian_shadow(rect(0.14, -0.22, 0.0).reshape(S, S), 0.12 * px_per_unit).reshape(-1) * 0.6
    contact = gaussian_shadow(rect(0.0, -0.02, 0.0).reshape(S, S), 0.03 * px_per_unit).reshape(-1) * 0.7
    shadow = (1 - (1 - cast) * (1 - contact)) * edge_fade(S)
    out_a = alpha + (1 - alpha) * shadow
    out_rgb = np.where(out_a[:, None] > 0, rgb * alpha[:, None] / np.maximum(out_a[:, None], 1e-6), 0)
    img = Image.fromarray((np.clip(np.concatenate([out_rgb, out_a[:, None]], 1), 0, 1).reshape(S, S, 4) * 255).astype(np.uint8))
    img = img.resize((max(w, h), max(w, h)), Image.LANCZOS)
    # crop to the requested aspect (the cap is wider than long)
    W = max(w, h)
    left, top_ = (W - w) // 2, (W - h) // 2
    img = img.crop((left, top_, left + w, top_ + h))
    img.save(os.path.join(OUT, name + ".png"), optimize=True)
    meta = {"capW": CAP_W / (2 * half) * W / w, "centreY": (0.5 - (CAP_H * LIFT * 0.5 - centre_v) / (2 * half)) * W / h - top_ / h}
    return os.path.join(OUT, name + ".png"), meta


def write_header(entries, metas):
    lines = ["#pragma once", "// Generated by art/render_art.py: ray-traced knob / fader renders (PNG) and their geometry.",
             "// Do not edit by hand; change the script and re-run it.", "#include <cstddef>", "", "namespace art", "{"]
    for name, path in entries:
        data = open(path, "rb").read()
        lines.append(f"inline const unsigned char {name}[] = {{")
        for i in range(0, len(data), 24):
            lines.append("    " + ",".join(str(b) for b in data[i:i + 24]) + ",")
        lines.append("};")
        lines.append(f"inline constexpr std::size_t {name}Size = {len(data)};")
        lines.append("")
    for key, value in metas.items():
        lines.append(f"inline constexpr float {key} = {value:.6f}f;")
    lines.append("} // namespace art")
    dst = os.path.join(ROOT, "worship-keys", "Source", "RenderedArt.h")
    with open(dst, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", dst, os.path.getsize(dst) // 1024, "KB")


if __name__ == "__main__":
    size = int(sys.argv[1]) if len(sys.argv) > 1 else 320
    silver, m = render_knob("knob_silver", size, (0.93, 0.93, 0.94))
    black, _ = render_knob("knob_black", size, (0.10, 0.10, 0.11), black=True)
    cap, cm = render_cap("fader_cap", 200, 176, (0.90, 0.90, 0.91))
    metas = {"knobCx": m["cx"], "knobTopCy": m["cy"], "knobTopR": m["topR"], "knobBodyR": m["bodyR"], "knobBaseCy": m["baseCy"],
             "squash": m["squash"], "capWidth": cm["capW"], "capCentreY": cm["centreY"]}
    print(metas)
    write_header([("knobSilver", silver), ("knobBlack", black), ("faderCap", cap)], metas)

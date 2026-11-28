"""Packs the Blender renders (art/out) into worship-keys/Source/StageArt.cpp + StageArt.h:
hero images as JPEG, pedals and the fader cap as PNG, plus the positions measured in the renders.

    python art/embed_stage.py

Render first:  blender -b -P art/blender/{piano,synth,orchestra}.py -- art/out/hero_<name>.png
               (piano also writes the pressed-key renders + key outlines, synth the empty stage,
                orchestra the per-section playing frames)
               blender -b -P art/blender/board.py -- art/out/board_<pack>.png <pack>
               blender -b -P art/blender/cap.py -- art/out/pedals
"""
import io, os
import numpy as np
from PIL import Image


def fade_edges(im, margin=0.1):
    """Fades the shadow catcher's faint alpha to nothing at the border, so no box edge shows."""
    a = np.asarray(im).astype(float)
    h, w = a.shape[:2]
    fx = np.clip(np.minimum(np.arange(w), w - 1 - np.arange(w)) / (margin * w), 0, 1)
    fy = np.clip(np.minimum(np.arange(h), h - 1 - np.arange(h)) / (margin * h), 0, 1)
    a[..., 3] *= np.outer(fy, fx)
    return Image.fromarray(a.astype(np.uint8))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "art", "out")
SRC = os.path.join(ROOT, "worship-keys", "Source")
PEDALS = ["black", "cream", "red", "blue", "teal", "purple", "orange", "silver", "gold", "green", "pink", "white"]

assets = []   # (name, bytes)
for hero in ("piano", "synth", "orchestra"):
    im = Image.open(os.path.join(OUT, f"hero_{hero}.png")).convert("RGB")
    im = im.resize((1600, round(1600 * im.height / im.width)), Image.LANCZOS)
    buf = io.BytesIO(); im.save(buf, "JPEG", quality=88, optimize=True, progressive=False)
    assets.append((f"hero_{hero}", buf.getvalue()))
# the synth's empty stage (the STAGE view draws the live waveform on it)
im = Image.open(os.path.join(OUT, "hero_synth_stage.png")).convert("RGB")
im = im.resize((1600, round(1600 * im.height / im.width)), Image.LANCZOS)
buf = io.BytesIO(); im.save(buf, "JPEG", quality=88, optimize=True)
assets.append(("hero_synth_stage", buf.getvalue()))

# piano: every key's outline (and its damper's), plus the pressed renders cropped to where the keys and dampers are
piano_keys = []
for line in open(os.path.join(OUT, "hero_piano_keys.txt")):
    parts = line.split("|")
    a = parts[0].split()
    n = int(a[2])
    key = [float(v) for v in a[3:3 + 2 * n]]
    damper = []
    if len(parts) > 1:
        b = parts[1].split()
        damper = [float(v) for v in b[1:1 + 2 * int(b[0])]]
    piano_keys.append((a[1] == "1", key, damper))
allx = [v for _, k, d in piano_keys for v in (k + d)[0::2]]
ally = [v for _, k, d in piano_keys for v in (k + d)[1::2]]
EMB_W = 1600
ref = Image.open(os.path.join(OUT, "hero_piano.png"))
EMB_H = round(EMB_W * ref.height / ref.width)
px0, py0 = int(min(allx) * EMB_W) - 4, int(min(ally) * EMB_H) - 4
px1, py1 = int(max(allx) * EMB_W) + 5, int(max(ally) * EMB_H) + 5
piano_down = (px0 / EMB_W, py0 / EMB_H, px1 / EMB_W, py1 / EMB_H)
for which in ("wdown", "bdown"):
    im = Image.open(os.path.join(OUT, f"hero_piano_{which}.png")).convert("RGB").resize((EMB_W, EMB_H), Image.LANCZOS)
    buf = io.BytesIO(); im.crop((px0, py0, px1, py1)).save(buf, "JPEG", quality=92, optimize=True)
    assets.append((f"hero_piano_{which}", buf.getvalue()))

# orchestra: each section's playing frames, cropped to the section (in the order of the engine's buses)
ORCH = [("strings", "strings"), ("brass", "brass"), ("low", "lowEnd"), ("timpani", "timpani"), ("hits", "hits")]
orch_meta = {}
for line in open(os.path.join(OUT, "hero_orchestra_sections.txt")):
    a = line.split()
    orch_meta[a[0]] = ([float(v) for v in a[1:5]], int(a[5]), a[6] == "strike")
for name, _ in ORCH:
    for f in range(orch_meta[name][1]):
        im = Image.open(os.path.join(OUT, f"hero_orchestra_{name}_{f}.png")).convert("RGB")
        buf = io.BytesIO(); im.save(buf, "JPEG", quality=86, optimize=True)
        assets.append((f"orch_{name}_{f}", buf.getvalue()))

boards = {}
for pack in ("keys", "synth", "orchestra"):
    im = Image.open(os.path.join(OUT, f"board_{pack}.png")).convert("RGB")
    corner = im.getpixel((4, 4))
    im = im.resize((2400, round(2400 * im.height / im.width)), Image.LANCZOS)
    buf = io.BytesIO(); im.save(buf, "JPEG", quality=90, optimize=True)
    assets.append((f"board_{pack}", buf.getvalue()))
    pedals_meta = {}
    for line in open(os.path.join(OUT, f"board_{pack}_meta.txt")):
        parts = line.split()
        pedals_meta[parts[0]] = [float(v) for v in parts[1:]]
    boards[pack] = (corner, pedals_meta)
im = fade_edges(Image.open(os.path.join(OUT, "pedals", "fader_cap.png")).convert("RGBA"), 0.18)
buf = io.BytesIO(); im.save(buf, "PNG", optimize=True)
assets.append(("fader_cap", buf.getvalue()))


def read_meta(path):
    meta = {}
    for line in open(path):
        k, v = line.split()
        meta[k] = float(v)
    return meta


cap = read_meta(os.path.join(OUT, "pedals", "cap_meta.txt"))

h = ["#pragma once", "// Generated by art/embed_stage.py from the Blender renders in art/blender. Do not edit by hand.", "#include <cstddef>", "",
     "namespace stageart", "{", "struct Blob { const unsigned char* data; std::size_t size; };", ""]
for name, data in assets:
    h.append(f"extern const Blob {name};")
h.append("")
h.append(f"constexpr int numPedalColours = {len(PEDALS)};")
h.append("enum PedalColour { " + ", ".join(PEDALS) + " };")
h.append("")
h.append("// The grand piano: per key (A0..C8) its outline in the hero image and its damper's (image fractions, convex,")
h.append("// covering both the resting and the pressed position). hero_piano_wdown / _bdown are the hero with every white /")
h.append("// black key pressed (dampers lifted), cropped to pianoDown.")
h.append("struct PianoKey { bool black; int n; float pts[24]; int dn; float dpts[24]; };")
h.append(f"inline constexpr float pianoDown[4] {{ {piano_down[0]:.6f}f, {piano_down[1]:.6f}f, {piano_down[2]:.6f}f, {piano_down[3]:.6f}f }};")
rows = []
for black, k, d in piano_keys:
    fk = ", ".join(f"{v:.5f}f" for v in k) or "0"
    fd = ", ".join(f"{v:.5f}f" for v in d) or "0"
    rows.append(f"{{ {'true' if black else 'false'}, {len(k) // 2}, {{ {fk} }}, {len(d) // 2}, {{ {fd} }} }}")
h.append("inline const PianoKey pianoKeys[88] {\n    " + ",\n    ".join(rows) + "\n};")
h.append("")
h.append("// The orchestra: per section (the engine's bus order), where its playing frames go in the hero image and the frames.")
h.append("struct OrchSection { float l, t, r, b; int frames; bool strike; const Blob* images[8]; };")
srows = []
for name, _ in ORCH:
    (l, t, r, b), n, strike = orch_meta[name]
    imgs = ", ".join(f"&orch_{name}_{f}" for f in range(n))
    srows.append(f"{{ {l:.6f}f, {t:.6f}f, {r:.6f}f, {b:.6f}f, {n}, {'true' if strike else 'false'}, {{ {imgs} }} }}")
h.append("inline const OrchSection orchSections[5] {\n    " + ",\n    ".join(srows) + "\n};")
h.append("")
h.append("// Pedalboard renders (perspective): per pedal, its bounding box, LED, and the squash of a circle on its top face;")
h.append("// per knob its centre, top radius (fraction of the image width) and whether its pointer is printed dark.")
h.append("// Positions are fractions of the image width / height.")
h.append("struct BoardPedal { float l, t, r, b, ledX, ledY, squash; int knobs; float kx[3], ky[3], kr[3]; bool kdark[3]; };")
h.append("struct Board { const Blob* image; float aspect; unsigned int background; int count; BoardPedal pedals[9]; };")
for pack, (corner, m) in boards.items():
    rows = []
    for i in range(int(m["count"][0])):
        l, t, r, b = m[f"p{i}"]
        lx, ly = m[f"p{i}_led"]
        sq = m[f"p{i}_sq"][0]
        ks = [m[f"p{i}_k{j}"] for j in range(3) if f"p{i}_k{j}" in m]
        kx = [k[0] for k in ks] + [0.0] * (3 - len(ks))
        ky = [k[1] for k in ks] + [0.0] * (3 - len(ks))
        kr = [k[2] for k in ks] + [0.0] * (3 - len(ks))
        kd = ["true" if k[3] > 0.5 else "false" for k in ks] + ["false"] * (3 - len(ks))
        f = lambda v: f"{v:.5f}f"
        rows.append("{ " + ", ".join(map(f, (l, t, r, b, lx, ly, sq))) + f", {len(ks)}, {{ " + ", ".join(map(f, kx)) + " }, { "
                    + ", ".join(map(f, ky)) + " }, { " + ", ".join(map(f, kr)) + " }, { " + ", ".join(kd) + " } }")
    colour = 0xff000000 | (corner[0] << 16) | (corner[1] << 8) | corner[2]
    h.append(f"inline const Board board{pack.capitalize()} {{ &board_{pack}, {m['aspect'][0]:.6f}f, 0x{colour:08x}u, {len(rows)}, {{")
    h.append("    " + ",\n    ".join(rows))
    h.append("} };")
h.append("")
for k, v in cap.items():
    h.append(f"constexpr float cap_{k} = {v:.6f}f;")
h.append("} // namespace stageart")
with open(os.path.join(SRC, "StageArt.h"), "w", newline="\n") as f:
    f.write("\n".join(h) + "\n")

c = ["// Generated by art/embed_stage.py from the Blender renders in art/blender. Do not edit by hand.", '#include "StageArt.h"', "",
     "namespace stageart", "{", "namespace", "{"]
for name, data in assets:
    c.append(f"const unsigned char {name}_data[] = {{")
    for i in range(0, len(data), 40):
        c.append("    " + ",".join(str(b) for b in data[i:i + 40]) + ",")
    c.append("};")
c.append("} // namespace")
c.append("")
for name, data in assets:
    c.append(f"const Blob {name} {{ {name}_data, sizeof ({name}_data) }};")
c.append("")
c.append("} // namespace stageart")
with open(os.path.join(SRC, "StageArt.cpp"), "w", newline="\n") as f:
    f.write("\n".join(c) + "\n")
total = sum(len(d) for _, d in assets)
print(f"{len(assets)} assets, {total // 1024} KB")

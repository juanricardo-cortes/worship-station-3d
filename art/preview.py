from PIL import Image
import os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
bg = Image.new("RGBA", (900, 420), (30, 32, 36, 255))
for i, n in enumerate(["knob_silver", "knob_black"]):
    k = Image.open(os.path.join(OUT, n + ".png"))
    bg.alpha_composite(k, (20 + i * 330, 20))
c = Image.open(os.path.join(OUT, "fader_cap.png"))
bg.alpha_composite(c, (680, 120))
bg.save(os.path.join(OUT, "preview.png"))

# Worship Station 3D

The same instruments as [vst-worship-keys](https://github.com/juanricardo-cortes/vst-worship-keys)
(Worship Station: Keys + Synth + Orchestra, plus Worship Keys and Anthem Synth on their own) with the same
sounds, presets, favorites, transpose pads and controller setup, in a new **modern premium hardware** look:

- **Ray-traced machined knobs**: aluminium (with knurled grips and a spun top), black anodized, and champagne.
  Each has a soft light ring on the panel in the pack's colour.
- **Long-throw faders** with brushed aluminium caps and lit level strips.
- **Anodized graphite panels** with diamond-cut edges, **glass OLED displays** and **backlit keys** with LED bars.
- **Inter** typeface throughout.

![Worship Station 3D](art/screens/station_synth.png)

The 3D builds use their own names and plugin IDs (**Worship Station 3D**, **Worship Keys 3D**,
**Anthem Synth 3D**), so they install next to the classic ones. Sample folders and controller settings
(`%APPDATA%\WorshipStation`) are shared, so favorites, learned pads and MIDI mappings carry over.

## How the look is made

`art/render_art.py` ray-marches the knobs and fader cap (numpy: signed-distance geometry, a studio
environment of soft boxes, anisotropic brushed-metal reflections, cast and contact shadows). It writes the
PNGs into `worship-keys/Source/RenderedArt.h`, together with the perspective constants that the code uses to draw
the pointer and light ring so they line up with the render. Re-run it after changing the geometry or lighting:

    python art/render_art.py          # 320 px renders (the code downsamples per on-screen size)
    python art/embed_fonts.py         # regenerates UiFonts.h from art/fonts

All drawing goes through `worship-keys/Source/HardwareLook.h` (`hw::drawKnob`, `drawFader`, `drawButton`,
`drawLCD`, `drawPlate`, `hw::PremiumLookAndFeel`, ...), so each plugin's editor only picks its accent colours.

Build, install and test instructions are in each folder's README (`worship-station/`, `worship-keys/`, `anthem-synth/`).

## Fonts

Inter (https://github.com/rsms/inter), SIL Open Font License 1.1. See `art/fonts/Inter-LICENSE.txt`.

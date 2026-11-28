# Worship Station 3D

The same instruments as [vst-worship-keys](https://github.com/juanricardo-cortes/vst-worship-keys)
(Worship Station: Keys + Synth + Orchestra, plus Worship Keys and Anthem Synth on their own) with the same
sounds, presets, favorites, transpose pads, MIDI learn and controller setup, in a completely different interface:

- **STAGE** (the main view): each pack shows its instrument, rendered in 3D on a lit stage (a concert grand,
  a flagship synth, an orchestra stage) with the patch name over it. Under it is a **pedalboard**: every section is a
  3D effect pedal on a rendered board (patch cables, power chain, printed legends) with live knobs and an LED that
  lights when the section is in use. Tap a pedal and it opens with all of that section's controls.
- **EASY**: the big faders (knobs on the Synth) for mid-song control, with MIDI learn.
- **MIXER**: every control, section by section.
- The Orchestra's playing styles (Stabs / Sustain / Stab + Hold / Marcato) sit right above its pedals.
- Pack tabs in Worship Station show each instrument, too.

![Keys](art/screens/station_keys.png)
![An opened pedal](art/screens/station_keys_pedal.png)
![Synth](art/screens/station_synth.png)
![Orchestra](art/screens/station_orchestra.png)

The 3D builds use their own names and plugin IDs (**Worship Station 3D**, **Worship Keys 3D**,
**Anthem Synth 3D**), so they install next to the classic ones. Sample folders and controller settings
(`%APPDATA%\WorshipStation`) are shared, so favorites, learned pads and MIDI mappings carry over.

## How the art is made

Everything is rendered from scripts, so it can be changed and re-rendered:

| Script | What it makes |
|---|---|
| `art/blender/piano.py`, `synth.py`, `orchestra.py` | The stage images (Blender, Cycles) |
| `art/blender/board.py` | Each pack's whole pedalboard (pedals, knobs, legends, cables), plus where each knob and LED is |
| `art/blender/pedal.py` | Single pedals in 12 colours (the icon on an opened pedal's panel) |
| `art/blender/cap.py` | The MIXER fader cap |
| `art/render_art.py` | The machined knobs (a small numpy ray-marcher) and their perspective constants |
| `art/embed_stage.py` | Packs the Blender renders into `worship-keys/Source/StageArt.cpp/.h` |
| `art/embed_fonts.py` | Embeds the Inter font as `UiFonts.h` |

    blender -b -P art/blender/piano.py -- art/out/hero_piano.png      (add "preview" for a quick half-size render)
    blender -b -P art/blender/board.py -- art/out/board_keys.png keys      (also synth, orchestra)
    blender -b -P art/blender/pedal.py -- art/out/pedals
    blender -b -P art/blender/cap.py -- art/out/pedals
    python art/render_art.py
    python art/embed_stage.py

The boards, pedals and knobs are rendered with the same 24-degree camera tilt, so the code can draw live knob
pointers and LEDs on the rendered board. The pedal order in `board.py` must match each editor's pedal list. All drawing goes through `worship-keys/Source/HardwareLook.h` (knobs, faders, buttons,
displays) and `StageLook.h` (`stage::StageView`, `stage::Pedal`, `stage::PedalPanel`). Each editor only lists its
pedals: which parameters go on the pedal, which ones open with it, and what lights the LED.

Build, install and test instructions are in each folder's README (`worship-station/`, `worship-keys/`, `anthem-synth/`).
`StageArt.cpp` has to be compiled into every target. The CMake files and the Android `.jucer` already include it.

## Fonts

Inter (https://github.com/rsms/inter), SIL Open Font License 1.1. See `art/fonts/Inter-LICENSE.txt`.

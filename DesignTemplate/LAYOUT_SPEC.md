# FluxRack — Custom UI & Graphical Layout Design Kit

Everything in this folder is scaled **1:1 to the real plugin editor (`1200 x 760 px`)** so you can design your own custom layout, theme, faceplate, or completely rearranged UI!

## Files Included
1. **`FluxRack_Layout_Template.svg`** — Fully layered vector blueprint (`1200 x 760`). Open directly in **Figma, Illustrator, Inkscape, Affinity Designer, Photopea, or Photoshop** — every module, knob, button, and canvas is in its own named layer group (`00_Background_And_Grid` through `08_Dimensions_And_Coordinates`).
2. **`FluxRack_Component_Kit.svg`** — Vector kit showing knob sizes, toggle buttons, dropdowns, signal-chain pills, and color swatches so you can customize individual controls or restyle the color palette.
3. **`FluxRack_Template_Wireframe.png`** — Crisp `1200 x 760` dark blueprint PNG with a 20px/100px snap grid and knob center crosshairs.
4. **`FluxRack_Template_TransparentOverlay.png`** — Transparent-background `1200 x 760` guide overlay. Drop this on a top layer at ~50% opacity in Photoshop, Krita, GIMP, or Procreate while painting your own background/faceplate underneath.
5. **`FluxRack_Reference_LiveUI.png`** — Clean `1200 x 760` render of the current live FluxRack interface for visual reference.

---

## Exact Region Coordinates (`1200 x 760 px`)

| Region | X | Y | Width | Height | Notes |
|---|---:|---:|---:|---:|---|
| **Header Bar** | 0 | 0 | 1200 | 68 | Logo, Signal Chain Bar, Preset Dropdown, IN/OUT Gain |
| **Logo Zone** | 14 | 8 | 190 | 52 | Put your custom plugin name/logo here |
| **Signal Chain Bar** | 208 | 22 | 635 | 38 | 4 reorderable module pills (`<` `>`) |
| **Preset Dropdown** | 857 | 20 | 185 | 28 | Factory presets selector |
| **Stereo IN Meter** | 10 | 78 | 36 | 672 | Live vertical L/R peak + RMS meter |
| **Stereo OUT Meter** | 1154 | 78 | 36 | 672 | Live vertical L/R peak + RMS meter |
| **Compressor Visual Window** | 54 | 78 | 1092 | 309 | Header bar + Split Waveform/Spectrum canvases |
| └─ Waveform Canvas | 64 | 120 | 531 | 259 | Live scrolling waveform + draggable Threshold + Transfer Curve |
| └─ Spectrum Canvas | 605 | 120 | 531 | 259 | Live 2048-pt FFT + draggable Low/High Frequency Handles |
| **Module 1: Noise Gate** | 54 | 397 | 254 | 353 | `ON`, `OPEN/CLOSED` LED, Atten Meter, 6 knobs |
| **Module 2: Focus Comp** | 318 | 397 | 286 | 353 | `ON`, GR Meter, 7 knobs |
| **Module 3: Total Steady** | 614 | 397 | 233 | 353 | `ON`, Dual Meters (`STEADY`, `LIMIT GR`), 4 hero knobs |
| **Module 4: Echo Delay** | 857 | 397 | 289 | 353 | `ON`, Tap Visualizer, `SYNC`, `PING-PONG`, 6 knobs |

---

## Complete Control & Parameter ID Checklist
You are **not locked** to the current positions! You can move modules anywhere, change the window size, swap knobs for sliders, or design a completely custom faceplate — just keep track of which controls you want:

- **Global:** `input_gain`, `output_gain`, Preset selector, Signal Chain Order bar
- **Noise Gate (6 knobs + 1 toggle + LED + meter):** `gate_bypass`, `gate_thresh`, `gate_range` (Floor), `gate_hyst`, `gate_attack`, `gate_hold`, `gate_release`
- **Focus Compressor (7 knobs + 2 toggles + visual window + meter):** `comp_bypass`, `comp_thresh`, `comp_ratio`, `comp_knee`, `comp_mix`, `comp_attack`, `comp_release`, `comp_makeup`, `comp_low_freq` (spectrum left handle), `comp_high_freq` (spectrum right handle), `comp_band_solo`
- **Total Steady (4 knobs + 1 toggle + 2 meters):** `total_bypass`, `total_steady`, `total_drive`, `total_ceiling`, `total_release`
- **Echo Delay (6 knobs + 3 toggles + 1 dropdown + tap visualizer):** `echo_bypass`, `echo_sync`, `echo_pingpong`, `echo_time_ms` / `echo_sync_div`, `echo_feedback`, `echo_mix`, `echo_duck`, `echo_lowcut`, `echo_highcut`

---

## How to Apply Your Custom Design to the VST3
When you're done designing:
1. **Option A — Full Custom Layout (Vector/Mockup):** Save your edited `.svg`, Figma screenshot, or PNG mockup into this folder and tell me to apply it — I'll update `PluginEditor.cpp`, `ModulePanels.h`, `FluxLookAndFeel.h`, and recompile `FluxRack.vst3` to match your exact layout and colors!
2. **Option B — Custom Artwork Skin (PNG Faceplate + Custom Knobs):** Export your faceplate background (`1200x760` or `2400x1520` @2x Retina PNG) with empty/dark cutouts for the dynamic canvases (Waveform, Spectrum, Meters, Echo Taps), plus any custom knob PNG/filmstrip if you want — I'll embed them right into the `.vst3` binary as JUCE `BinaryData` so it stays a single self-contained plugin!

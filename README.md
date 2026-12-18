# FluxRack 2.2 — Expandable Modular Studio Rack + Neural Amp Modeler (`.nam`) (Windows VST3 & macOS Apple Silicon AU/VST3)

**FluxRack 2.2** is an expandable modular studio effect rack (Windows 64-bit VST3/Standalone + macOS Apple Silicon AU `.component` / VST3 / Standalone `.app`) built with **C++20**, **JUCE 8**, and **MIT-licensed `NeuralAmpModelerCore`**.

## Real-World Screenshots

### Visual Focus Compressor & Expandable Modular Rack (*Obsidian Neon* Theme)
![FluxRack Focus Compressor & Vocal Chain Pro](docs/screenshots/fluxrack-focus-comp.png)

### Neural Guitar Amp (`.nam` Capture Player + Studio Cab IR)
![FluxRack Neural Guitar Amp & NAM Capture Player](docs/screenshots/fluxrack-nam-amp.png)

### Visual 5-Band Parametric EQ (*Blood Metal* Theme)
![FluxRack Visual Parametric EQ in Blood Metal Theme](docs/screenshots/fluxrack-eq.png)

---

## Expandable Modular Architecture (Never Runs Out of Screen Space!)
- **Expandable Signal Rail:** Load only the modules you need via **`+ ADD`**, reorder freely (`< >`), bypass via the glowing LED dot, or remove (`x`). Every tile shows a live mini-activity meter.
- **Morphing Hero Stage + Split Stage:** Click any module on the rail for its full-size interactive visualizer and big uncrowded knobs — or toggle **`SPLIT STAGE`** to view **2 modules side-by-side**.
- **Quick Mix Strip + A/B Compare:** Pinned bottom bar automatically maps 1 hero macro knob per active module + instant **A / B** rack comparison.
- **3 Live Switchable Studio Themes:** Switch instantly in the header between **Dark: Obsidian Neon**, **Light: Arctic White**, and **Dark: Blood Metal** (pitch black + blood-red highlights) — saved automatically with your DAW project!
- **GitHub Update Sniffer:** Non-blocking background check against `github.com/honkamies/FluxRack/releases/latest` (fails silently offline). Lights up **`UPDATE vX.Y.Z`** when a newer release is available and opens the download page on click!

## All 8 Built-In Studio Modules
1. **Noise Gate** — Hysteresis floor gate with 75 Hz detector HPF, draggable input-vs-threshold bar, and live Open/Closed indicator.
2. **Visual Parametric EQ** — 5-band zero-allocation EQ (`Low Cut`, `Low Shelf`, `Mid 1`, `Mid 2`, `Air Shelf`) with **5 draggable nodes directly on a live 2048-pt FFT spectrum**.
3. **Focus Compressor** — Split-View **Live Scrolling Waveform Compression Zone** (drag threshold directly on the waveform + transfer curve inset) + **FFT Frequency Focus Window** (drag Low/High handles for phase-coherent LR4 selective-band compression + Solo Band).
4. **Neural Guitar Amp & Cab IR (Powered by MIT `NeuralAmpModelerCore`)** —
   - **Real `.nam` Neural Capture Player:** Click **`LOAD .NAM`** or drag-and-drop any `.nam` file (WaveNet, A2-Full/Lite, LSTM, ConvNet — thousands of real tube amps & pedals free on [tone3000.com](https://www.tone3000.com)) straight onto the Amp panel!
   - **Automatic Sample-Rate Conversion & Loudness Normalization:** 48 kHz `.nam` captures play cleanly in 44.1 / 48 / 96 kHz DAW sessions with automatic `-18 dBFS` level normalization and DAW project state persistence.
   - **Rebuilt Built-In Tube Models:** 4× oversampled cascaded tube preamps (*Modern 5150*, *British Plexi*, *Dual Recto*, *Clean / Edge*) with authentic `3.3–4.2 kHz` Miller rolloffs, cascaded TS808 pre-tightener, true 4-band cascaded tone stack (`Bass / Mid / Treble / Presence`), and post-preamp **Depth / Sag (`98 Hz`)**.
   - **Studio Convolution Cabinet (`juce::dsp::Convolution`):** 3 rebuilt minimum-phase studio cab IRs (`4x12 V30 Tight Metal`, `4x12 Greenback Classic`, `2x12 Studio Open`) with steep `-36 dB/oct` fizz rolloff, **`Cab Bypass (Full Rig .nam)`** for full-rig NAM captures, PLUS **`LOAD .WAV IR`** / drag-and-drop for any third-party cabinet IR!
5. **Visual De-Esser** — Phase-coherent split-band sibilance suppressor (`2–12 kHz`) with `Listen Sibilance` solo mode.
6. **Total Steady** — RMS Auto-Leveler / Glue stage feeding a **1.5 ms lookahead brickwall peak limiter**.
7. **Echo Delay** — Stereo / Ping-Pong tempo-sync interpolated delay with feedback Low/High Cut, smart Ducking, and animated tap visualizer.
8. **Space Reverb** — Algorithmic *Vocal Plate*, *Studio Room*, and *Lush Hall* with Pre-Delay, Decay, Damping, Low-Cut, Stereo Width, Ducking, and decay visualizer.

## Pre-Built Downloads (Windows x64 & macOS Apple Silicon M-Series)
Download compiled releases directly from **[GitHub Releases](https://github.com/honkamies/FluxRack/releases)**:
- **Windows x64:** `FluxRack-Windows-x64-VST3.zip` — unzip and right-click `install_vst3.bat` → **Run as administrator**.
- **macOS Apple Silicon (M1/M2/M3/M4 `arm64`):** `FluxRack-macOS-AppleSilicon-arm64-AU-VST3.zip` — unzip and copy:
  - `FluxRack.component` → `~/Library/Audio/Plug-Ins/Components/`
  - `FluxRack.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
  - If macOS quarantine blocks the downloaded unsigned bundle, run:
    ```bash
    xattr -cr ~/Library/Audio/Plug-Ins/Components/FluxRack.component ~/Library/Audio/Plug-Ins/VST3/FluxRack.vst3
    ```

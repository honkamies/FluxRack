# FluxRack 2.0 — Expandable Modular Studio Rack (Windows VST3 & macOS Apple Silicon AU/VST3)

**FluxRack 2.0** is an expandable modular studio effect rack (Windows 64-bit VST3/Standalone + macOS Apple Silicon AU `.component` / VST3 / Standalone `.app`) built with **C++20** and **JUCE 8**.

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
4. **Modern Guitar Amp & Distortion** —
   - **4× Polyphase Oversampling** for smooth, alias-free high-gain harmonics.
   - **4 Circuit Models:** *Modern Hi-Gain (5150)*, *Crunch Plexi (Brit)*, *Recto Wall (Dual)*, and *Djent / Modern Fuzz* with cascaded asymmetric triodes, dynamic grid-bias shift, pre-gain TS-style **`TIGHT`** boost, interactive **3-band Tone Stack + Presence**, and dynamic **Power-Amp Tube Sag**.
   - **Real-Time Convolution Cabinet (`juce::dsp::Convolution`):** Includes **3 built-in studio cab IRs** (`4x12 V30 Modern`, `4x12 Greenback`, `2x12 Studio Open`), `Cab Bypass`, PLUS a **`LOAD .WAV IR`** button for any third-party cabinet impulse response!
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

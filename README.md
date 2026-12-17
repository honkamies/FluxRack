# FluxRack — Modular Dynamics & Space Plugin (Windows VST3 & macOS Apple Silicon AU/VST3)

**FluxRack** is a modular audio effect plugin (Windows 64-bit VST3/Standalone + macOS Apple Silicon AU `.component` / VST3 / Standalone `.app`) built with **C++20** and **JUCE 8**.

## Modules Included
1. **Noise Gate** — Stereo-linked hysteresis floor gate with 75 Hz detector HPF, Attack, Hold, Release, Floor range, and live Open/Closed status & attenuation meter.
2. **Focus Compressor (Visual Selective-Band Compressor)** —
   - **Live Scrolling Dynamics & Compression Zone Window**: Drag the threshold line directly on the live waveform to choose what peaks get squashed, watch the glowing Gain Reduction trace, scroll mouse wheel to adjust Ratio, and see the live Soft-Knee Transfer Curve inset.
   - **Live FFT Frequency Focus Window**: Drag the Low and High frequency handles (or slide the entire band) to compress *only* the chosen frequency range using phase-coherent 24 dB/oct Linkwitz-Riley crossovers. Includes a **Solo Band** audition button and double-click reset to Full Band.
3. **Total Steady (Overall Leveler & Brickwall Limiter)** —
   - Two-stage mastering module combining a smooth RMS **Steady Auto-Leveler** (evens out quiet and loud passages) with a **1.5 ms lookahead brickwall peak limiter** so the output stays locked-in, loud, and clip-free.
4. **Echo Delay** —
   - Interpolated stereo / Ping-Pong delay with Free ms or DAW BPM **Tempo Sync**, warm feedback **Low-Cut / High-Cut** damping, gentle saturation, smart **Echo Ducking**, and an animated tap decay visualizer.

## Modular Routing, Presets & Custom UI Template Kit
- Reorder all 4 modules in real time using the `<` `>` buttons in the top **Signal Chain Order** bar.
- Includes 6 factory presets (*Init / Clean Vocal*, *Broadcast Steady Voice*, *De-Harsh Vocal Mid Focus*, *Punchy Drum Bus*, *Lush Ping-Pong Echo Lead*, *Tight Bass Low-End Lock*).
- Includes a complete 1:1 (`1200 × 760`) UI design & paint-over kit in `DesignTemplate/`.

## Pre-Built Downloads (Windows x64 & macOS Apple Silicon M-Series)
Download compiled releases directly from **[GitHub Releases](https://github.com/honkamies/FluxRack/releases)**:
- **Windows x64:** `FluxRack-Windows-x64-VST3.zip` — unzip and right-click `install_vst3.bat` → **Run as administrator** to install into `C:\Program Files\Common Files\VST3\FluxRack.vst3`.
- **macOS Apple Silicon (M1/M2/M3/M4 `arm64`):** `FluxRack-macOS-AppleSilicon-arm64-AU-VST3.zip` — unzip and copy:
  - `FluxRack.component` → `~/Library/Audio/Plug-Ins/Components/`
  - `FluxRack.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
  - If macOS quarantine blocks the downloaded unsigned bundle, run:
    ```bash
    xattr -cr ~/Library/Audio/Plug-Ins/Components/FluxRack.component ~/Library/Audio/Plug-Ins/VST3/FluxRack.vst3
    ```

## Building From Source on Apple Silicon Mac
```bash
chmod +x build_macos_arm64.sh
./build_macos_arm64.sh --install
```

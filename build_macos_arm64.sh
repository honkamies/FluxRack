#!/usr/bin/env bash
set -euo pipefail

# FluxRack — Native macOS Apple Silicon (M1/M2/M3/M4 arm64) AU + VST3 + Standalone Builder
# Usage:
#   chmod +x build_macos_arm64.sh
#   ./build_macos_arm64.sh              # Build + test + package into dist/macos-arm64/
#   ./build_macos_arm64.sh --install    # Also install AU & VST3 into ~/Library/Audio/Plug-Ins/

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build-macos-arm64"
DIST_DIR="${SCRIPT_DIR}/dist/macos-arm64"

echo "=== Configuring FluxRack for macOS Apple Silicon (arm64) ==="
cmake -S "${SCRIPT_DIR}" -B "${BUILD_DIR}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="11.0"

echo "=== Building AU (.component), VST3 (.vst3), Standalone (.app) & DSP Tests ==="
cmake --build "${BUILD_DIR}" --config Release \
  --target FluxRack_AU FluxRack_VST3 FluxRack_Standalone FluxRackDspTests \
  --parallel "$(sysctl -n hw.ncpu)"

echo "=== Running Automated DSP Verification Suite ==="
"${BUILD_DIR}/FluxRackDspTests"

echo "=== Packaging & Ad-Hoc Signing for Local Apple Silicon Mac ==="
rm -rf "${DIST_DIR}"
mkdir -p "${DIST_DIR}"

cp -R "${BUILD_DIR}/FluxRack_artefacts/Release/AU/FluxRack.component"        "${DIST_DIR}/FluxRack.component"
cp -R "${BUILD_DIR}/FluxRack_artefacts/Release/VST3/FluxRack.vst3"           "${DIST_DIR}/FluxRack.vst3"
cp -R "${BUILD_DIR}/FluxRack_artefacts/Release/Standalone/FluxRack.app"      "${DIST_DIR}/FluxRack.app"

codesign --force --deep --sign - "${DIST_DIR}/FluxRack.component"
codesign --force --deep --sign - "${DIST_DIR}/FluxRack.vst3"
codesign --force --deep --sign - "${DIST_DIR}/FluxRack.app"

echo "=== Built Apple Silicon Bundles in: ${DIST_DIR} ==="
ls -la "${DIST_DIR}"

if [[ "${1:-}" == "--install" ]]; then
  echo "=== Installing to ~/Library/Audio/Plug-Ins/ ==="
  mkdir -p "${HOME}/Library/Audio/Plug-Ins/Components"
  mkdir -p "${HOME}/Library/Audio/Plug-Ins/VST3"
  rm -rf "${HOME}/Library/Audio/Plug-Ins/Components/FluxRack.component"
  rm -rf "${HOME}/Library/Audio/Plug-Ins/VST3/FluxRack.vst3"
  cp -R "${DIST_DIR}/FluxRack.component" "${HOME}/Library/Audio/Plug-Ins/Components/"
  cp -R "${DIST_DIR}/FluxRack.vst3"      "${HOME}/Library/Audio/Plug-Ins/VST3/"
  killall -9 AudioComponentRegistrar 2>/dev/null || true
  echo "Installed! Open Logic Pro, Ableton, or Reaper and rescan plugins."
fi

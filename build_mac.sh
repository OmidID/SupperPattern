#!/usr/bin/env bash
# Builds SuperPattern (AU + VST3 + Standalone) for this Mac and installs the plugins
# into ~/Library/Audio/Plug-Ins. Usage:  ./build_mac.sh [--test]
set -euo pipefail
cd "$(dirname "$0")"

if ! command -v cmake >/dev/null; then
  echo "cmake not found. Install it with:  brew install cmake"
  exit 1
fi

TESTS=OFF
[[ "${1:-}" == "--test" ]] && TESTS=ON

cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DSP_BUILD_TESTS=$TESTS
cmake --build build --config Release -j "$(sysctl -n hw.ncpu)"

if [[ "$TESTS" == "ON" ]]; then
  ctest --test-dir build -C Release --output-on-failure
fi

# Let macOS and hosts notice the new Audio Unit
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Installed:"
ls -d ~/Library/Audio/Plug-Ins/VST3/SuperPattern.vst3 ~/Library/Audio/Plug-Ins/Components/SuperPattern.component 2>/dev/null || true
echo "Standalone app: build/SuperPattern_artefacts/Release/Standalone/SuperPattern.app"

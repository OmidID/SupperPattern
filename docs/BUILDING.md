# Building SuperPattern

SuperPattern is a CMake project built on **JUCE 8**. CMake downloads JUCE (tag `8.0.9`) automatically the first time you configure.

## Requirements

| OS | Needs |
|---|---|
| macOS 11+ | Xcode or Command Line Tools (`xcode-select --install`), CMake ≥ 3.22 (`brew install cmake`) |
| Windows 10/11 | Visual Studio 2022 with *Desktop development with C++*, CMake ≥ 3.22 (included with VS) |
| Linux | GCC ≥ 11 or Clang ≥ 14, CMake ≥ 3.22, Ninja (optional) and the packages below |

Linux packages (Debian/Ubuntu):
```bash
sudo apt install build-essential cmake ninja-build git \
  libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libxcomposite-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev xvfb
```

## Quick build

### macOS
```bash
./build_mac.sh            # Release, installs AU + VST3 into ~/Library/Audio/Plug-Ins
```

### Any platform
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Results are in `build/SuperPattern_artefacts/Release/`:

| Folder | Contents |
|---|---|
| `AU/` | `SuperPattern.component` (macOS) |
| `VST3/` | `SuperPattern.vst3` |
| `Standalone/` | `SuperPattern.app` / `SuperPattern.exe` / `SuperPattern` |

By default (`SP_COPY_PLUGINS=ON`) the plugins are also copied into your user plug-in folders. On Windows that folder is under `C:\Program Files`, so either run the build from an administrator prompt or pass `-DSP_COPY_PLUGINS=OFF` and copy the plugins yourself.

## CMake options

| Option | Default | Meaning |
|---|---|---|
| `SP_COPY_PLUGINS` | `ON` | Install the plugins into the user's plug-in folders after building |
| `SP_BUILD_TESTS` | `OFF` | Build `SuperPatternTests` and register it with CTest |
| `SP_BUILD_SCREENSHOTS` | `OFF` | Build `SuperPatternScreenshots`, which renders `docs/images` |
| `JUCE_PATH` | — | Use a local JUCE checkout instead of downloading it |
| `CMAKE_OSX_ARCHITECTURES` | host | `"arm64;x86_64"` for a universal macOS build |
| `CMAKE_OSX_DEPLOYMENT_TARGET` | — | `11.0` is used for releases |

## Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DSP_BUILD_TESTS=ON -DSP_COPY_PLUGINS=OFF
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
# headless Linux: xvfb-run -a ctest --test-dir build --output-on-failure
```

The engine tests (`tests/EngineTests.cpp`) cover timing at 120 BPM, shuffle, flam, long notes, pattern changes on the bar, channels, bypass, RUN, PLAY ALL with SYNC off, hosts that don't report "playing", MIDI clock, rack add/remove/move, state save/restore, migration of old sessions, project files with the 20-item recent list, and MIDI export.

They use their own settings folder (`SUPERPATTERN_SETTINGS_DIR`), so your real recent-projects list isn't touched.

## Screenshots

```bash
cmake -B build -DSP_BUILD_SCREENSHOTS=ON -DSP_COPY_PLUGINS=OFF
cmake --build build --target SuperPatternScreenshots
./build/SuperPatternScreenshots docs/images        # Linux headless: xvfb-run -a …
```

This renders `main.png`, `toolbar.png`, `collapsed.png`, `steps-tie-flam.png` and `empty-rack.png` from demo content (`tools/RenderScreenshots.cpp`). Re-run it after UI changes.

## Continuous integration & releases

`.github/workflows/build.yml` runs on every push, pull request and tag:

1. **Build** on macOS (universal arm64 + x86_64), Windows (x64) and Linux (x86-64).
2. **Test** with CTest (under `xvfb` on Linux).
3. **Package** each platform as a zip or tar.gz, uploaded as workflow artifacts.
4. **Release**: when the pushed ref is a tag `v*`, a GitHub Release is created with the three packages and generated release notes.

### Making a release

1. Update `VERSION` in `CMakeLists.txt` (`project(SuperPattern VERSION x.y.z …)`) and add a section to `CHANGELOG.md`.
2. Commit, then tag and push:
   ```bash
   git tag v1.0.0
   git push origin main --tags
   ```
3. The workflow builds, tests and publishes **SuperPattern-1.0.0-macOS.zip**, **-Windows.zip** and **-Linux.tar.gz** to the release. If the tag doesn't match the CMake version, the release job fails.

### Signing

Release binaries are ad-hoc signed on macOS. They are **not notarized**, and the Windows binaries are not code-signed. To notarize later, add a Developer ID certificate as repository secrets and a `codesign` / `notarytool` step to the macOS job.

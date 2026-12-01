# Platforms: install & MIDI routing

SuperPattern is cross-platform, built with JUCE.

| | macOS 11+ | Windows 10/11 x64 | Linux x86-64 |
|---|---|---|---|
| AU | ✅ | — | — |
| VST3 | ✅ | ✅ | ✅ |
| Standalone | ✅ | ✅ | ✅ |
| Built-in virtual port `SuperPattern Out` | ✅ CoreMIDI | ❌ use loopMIDI | ✅ ALSA |
| Recommended loopback port | IAC Driver | loopMIDI | the built-in port, or ALSA/JACK |
| Status | used daily with MPC Beats | built by CI, feedback welcome | built and tested by CI |

Prebuilt downloads are on the [Releases page](https://github.com/OmidID/SupperPattern/releases). To build it yourself, see [BUILDING.md](BUILDING.md).

---

## macOS

### Install
Unzip `SuperPattern-x.y.z-macOS.zip`, then copy:

| File | To |
|---|---|
| `SuperPattern.component` | `~/Library/Audio/Plug-Ins/Components/` |
| `SuperPattern.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `SuperPattern.app` | `/Applications/` |

(`~/Library` is hidden in Finder. Use **Go → Go to Folder…** and paste the path.)

### First run (unsigned build)
Release builds are **not notarized by Apple**, so macOS may block them as downloaded from the internet. Remove the quarantine flag once:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/SuperPattern.component
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/SuperPattern.vst3
xattr -dr com.apple.quarantine /Applications/SuperPattern.app
```

Then rescan plugins in your host. For Audio Units you can also run `killall -9 AudioComponentRegistrar` and restart the host. Logic and GarageBand list it under **AU Instruments → OmidID → SuperPattern**.

Building from source on your own Mac avoids this step (`./build_mac.sh`).

### MIDI routing
- **IAC Driver** (recommended): Audio MIDI Setup → Window → Show MIDI Studio → IAC Driver → **Device is online**. SuperPattern picks *IAC Driver Bus 1* automatically for MIDI OUT and SYNC IN.
- **SuperPattern Out** (virtual port): created automatically and visible to other apps. Hosts can't see a port created by a plugin running inside that same host (MPC Beats is one), so use IAC there.

---

## Windows

### Install
Unzip `SuperPattern-x.y.z-Windows.zip`, then copy:

| File | To |
|---|---|
| `SuperPattern.vst3` (folder) | `C:\Program Files\Common Files\VST3\` |
| `SuperPattern.exe` | anywhere, e.g. `C:\Program Files\SuperPattern\` |

Rescan plugins in your host. Windows SmartScreen may warn on first launch of the `.exe` because it is unsigned. Choose **More info → Run anyway**.

### MIDI routing
Windows has **no built-in virtual MIDI ports**, so `SuperPattern Out` isn't available. Install **loopMIDI** (free, Tobias Erichsen) and create a port:

1. loopMIDI → type a name → **+**.
2. In SuperPattern, set **MIDI OUT** to that port, and **SYNC IN** to it as well if your host sends clock there. Press **↻** if the port was created while SuperPattern was open.
3. In your host or MPC, use the same port as the track's input, as in [MPC_BEATS.md](MPC_BEATS.md).

Hosts that route plugin MIDI (Ableton Live, Bitwig, Reaper, FL Studio…) can use **To host** instead, without loopMIDI.

---

## Linux

### Install
```bash
tar xzf SuperPattern-x.y.z-Linux.tar.gz
mkdir -p ~/.vst3 && cp -r SuperPattern-x.y.z-Linux/SuperPattern.vst3 ~/.vst3/
install -m 755 SuperPattern-x.y.z-Linux/SuperPattern ~/.local/bin/   # standalone
```

Runtime libraries (usually already installed): ALSA, X11, Freetype, Fontconfig.
On Debian/Ubuntu: `sudo apt install libasound2 libx11-6 libxext6 libxrandr2 libxinerama1 libxcursor1 libfreetype6 libfontconfig1`.

### MIDI routing
- **SuperPattern Out** is an ALSA sequencer port. Connect it with your host's MIDI input settings, `aconnect`, `qjackctl` or a patchbay. Through `a2jmidid`, JACK and PipeWire setups see it too.
- Hosts that route plugin MIDI (Bitwig, Reaper, Ardour, Carla…) can use **To host**.
- For clock: choose the port your host sends MIDI clock to in **SYNC IN**, or simply follow the host transport with SYNC on.

---

## Where settings live

The recent-projects list is stored in:

| OS | Path |
|---|---|
| macOS | `~/Library/Application Support/SuperPattern/SuperPattern.settings` |
| Windows | `%APPDATA%\SuperPattern\SuperPattern.settings` |
| Linux | `~/.config/SuperPattern/SuperPattern.settings` |

Projects (`.superpattern`) are saved wherever you choose. The default folder is your Music folder.

# Changelog

All notable changes to SuperPattern are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/) and the project uses [Semantic Versioning](https://semver.org/).

## [1.0.0] – 2026-12-01

First public release.

### Rack
- Empty rack with **+ ADD DEVICE**. New devices go to the bottom and are named *Pattern N*.
- Device header: collapse/expand with a one-line live summary, rename by double-click, MIDI channel per device, **RUN** (play only this device), **BYPASS**, move up/down, remove.
- **Collapse all / Expand all**.
- Device architecture (`sp::Device` plus registries) ready for more device types.

### Drum Pattern Sequencer
- 10 lanes with their own notes, 1–64 steps, 32 patterns (banks A–D), pattern change on the next bar.
- Resolution from 1/2 to 1/128 including triplets, per-pattern shuffle with an amount knob, flam with flam time, gate.
- Three dynamics (Hard / Medium / Soft) with editable velocities, plus Shift / Option click shortcuts and drag painting.
- **Tie**: long notes over several steps (Tie button or Cmd/Ctrl-drag).
- Note names can be typed (`A4`, `C#3`, `Bb2`, middle C = C3) or entered as numbers.
- **Note preview** when clicking Select buttons and changing notes (each can be turned off in Settings).
- Edit menu: copy / paste / clear / shift / randomize / alter, for the whole pattern or one lane.
- MIDI export: **Save .mid** and **Drag MIDI**.

### Transport & sync
- **PLAY ALL / STOP ALL**, **SYNC** on/off, internal BPM.
- MIDI clock input (**SYNC IN**): Start, Stop, Continue, Song Position Pointer, tempo.
- Works with hosts that don't report transport to plugins (MPC Beats).

### MIDI routing
- **MIDI OUT** to any port (IAC Driver, loopMIDI, hardware), a built-in virtual port on macOS and Linux, and optional plugin MIDI out (**To host**).

### Projects
- `.superpattern` project files: New, Open, Save, Save as, plus the **20 most recent** projects.
- The host saves the complete rack with its own project.
- Old 0.x sessions load automatically.

### Build
- AU / VST3 / Standalone for macOS (universal), Windows and Linux.
- Engine tests (CTest), screenshot renderer, GitHub Actions build and release.

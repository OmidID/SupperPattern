# Changelog

All notable changes to SuperPattern are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/) and the project uses [Semantic Versioning](https://semver.org/).

## [1.1.1] – 2026-12-01

### App icon
- SuperPattern now has its own app icon (four step pads), shown in the Dock, Finder and on Windows.

### Mac App Store
- New Mac App Store edition: the Standalone app with an **AUv3** plugin inside, sandboxed, for macOS 12+.
- Recent projects keep working in the sandbox (the app remembers access to each recent file).

### macOS installer
- New **`SuperPattern-x.y.z-macOS.pkg`** installer for AU, VST3 and the Standalone app (each optional). It installs into `/Library/Audio/Plug-Ins` and `/Applications`.
- macOS builds are signed with a Developer ID and notarized by Apple, so the `xattr` quarantine step is no longer needed.

### Project
- New website: [superpattern.toranux.com](https://superpattern.toranux.com).
- The project moved to [github.com/Toranux/SuperPattern](https://github.com/Toranux/SuperPattern). Plugin hosts now list SuperPattern under **Toranux** (was OmidID).
- macOS bundle ID is now `com.toranux.superpattern`. Saved projects, host sessions and plugin identity (AU/VST3 codes) are unchanged.

## [1.1.0] – 2026-12-01

### Melody Pattern Sequencer (new device)
- Melodic pattern device for bass lines, leads and arpeggios, in **+ ADD DEVICE**.
- **Rhythm ring** (notes spread evenly over 16 or 32 steps, drag to change or turn) and an independent **Ties ring**. Rhythm steps play notes. Tie steps play no note: they hold the sounding note and slide its pitch to the next one with MIDI pitch bend (**Glide** time, **Bend range** to match the synth). There can be more ties than notes, and a rhythm note wins on a shared step.
- **Tonality**: key, 7 diatonic and 5 colour modes, and Atonal. Fixed 3-octave range with a selectable start, 7 notes per octave.
- **Harmony** per pattern: one chord per bar (1/2/4/8 bars), generated automatically. Click, drag up/down, or drag onto another bar to swap.
- **Pitch pad** to draw the melody line. It snaps to chord tones, chord tones on beats, or the whole scale, and erased parts are silent.
- **Automatic arpeggio** over 2–5 chord notes (up, down, up-down, random).
- Docs: "How it works" in the README and User Guide, with new screenshots.
- 32 patterns (A–D × 1–8), gate, velocity, accent, swing, Edit menu (copy/paste pattern or harmony, shift, random rhythm, new melody), Save .mid and Drag MIDI.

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

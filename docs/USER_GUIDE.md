# SuperPattern User Guide

This guide covers every control in SuperPattern. For installation and MIDI routing on your computer, see [PLATFORMS.md](PLATFORMS.md). For MPC Beats, see [MPC_BEATS.md](MPC_BEATS.md).

- [Concepts](#concepts)
- [The toolbar](#the-toolbar)
- [Devices in the rack](#devices-in-the-rack)
- [Drum Pattern Sequencer](#drum-pattern-sequencer)
- [Projects and saving](#projects-and-saving)
- [Settings](#settings)
- [Mouse & keyboard reference](#mouse--keyboard-reference)
- [FAQ](#faq)

---

## Concepts

- **SuperPattern only sends MIDI.** It never makes sound. Route its output to the instruments that should play.
- The window is a **rack**. You add **devices** to it, and every device is an independent sequencer with its own patterns and its own **MIDI channel**.
- All devices share one **transport**. It can come from MIDI clock, the host, or SuperPattern's own clock. A single device can also be started by itself with **RUN**.

![Main window](images/main.png)

---

## The toolbar

![Toolbar](images/toolbar.png)

### Row 1

| Control | Description |
|---|---|
| **PROJECT ▾** | New, Open…, Save, Save as…, and the 20 most recent projects. See [Projects](#projects-and-saving). |
| Project name | Name of the current `.superpattern` file, or *Untitled project*. Hover to see the full path. |
| **+ ADD DEVICE ▾** | Adds a device of the chosen type at the bottom of the rack. |
| **▶ PLAY ALL** | Starts the internal transport. Every device that is not bypassed plays from the start. The button lights while the transport runs, whatever started it. |
| **■ STOP ALL** | Stops the internal transport **and** every device started with RUN. |
| **SYNC** | **On** (amber): follow MIDI clock from *SYNC IN*, or the host's transport. **Off**: ignore clock and host, and use the BPM field with PLAY / STOP. |
| **BPM** | Internal tempo. Drag it, or double-click and type. While an external clock or host is driving playback, it shows the incoming tempo and is greyed out. |

### Row 2

| Control | Description |
|---|---|
| **MIDI OUT** | Where notes go. *None*, *SuperPattern Out (virtual)* (macOS and Linux), or any MIDI output on your computer (IAC Driver bus, loopMIDI port, hardware interface…). |
| **SYNC IN** | MIDI input that SuperPattern listens to for clock: Start, Stop, Continue, Song Position Pointer and 24-PPQN clock. Notes on this port are ignored. |
| **↻** | Re-reads the list of MIDI ports, for example after you plug in a device or create a loopMIDI port. |
| **To host** | Also send notes to the plugin's own MIDI output, for hosts that can route it (Ableton Live, Bitwig, Reaper…). **Keep it off in MPC Beats**, where it reaches only the selected track. |
| Status | What drives playback (`▶ MIDI clock`, `▶ host`, `▶ internal` or `■ stopped`), the current BPM, and how many devices are playing. |
| **Collapse all / Expand all** | Fold or unfold every device. |
| **⚙ Settings** | Preview options. See [Settings](#settings). |

### How playback is chosen

SuperPattern picks the first source in this list that applies:

1. **MIDI clock** on SYNC IN is running (needs SYNC on).
2. The **host** is playing (needs SYNC on). This includes hosts that only move the song position without saying "playing".
3. **PLAY ALL** is on, using the internal BPM.
4. Otherwise, only devices started with **RUN** play, each from its own beginning, at the current tempo.

When the transport starts, every non-bypassed device starts at step 1. A pattern change requested during playback happens on the next bar line.

---

## Devices in the rack

![Collapsed rack](images/collapsed.png)

Every device has the same header:

| Control | Description |
|---|---|
| **▼ / ▶** | Collapse or expand. You can also **double-click the empty part of the header**. |
| **Name** | **Double-click to rename.** New devices are called *Pattern 1*, *Pattern 2*, and so on. |
| **CH** | MIDI channel 1–16 that this device sends on. |
| **RUN** | Starts **only this device** while the transport is stopped, so you can audition one part. It lights whenever the device is playing, including with the main transport. |
| **BYPASS** | Turns the device off. It sends nothing until you turn it back on. |
| **▲ ▼** | Move the device up or down. Order is only visual and has no effect on timing. |
| **✕** | Remove the device. You are asked to confirm. |

The thin strip on the left is **green** while the device plays and **red** when it is bypassed.

A **collapsed** device shows on one line: the current pattern (e.g. `A1`), its length and resolution, *shuffle* and *muted* flags, and a **mini step view** of the current page with the playhead.

---

## Drum Pattern Sequencer

The first device type. It has 10 lanes (notes), up to 64 steps, and 32 patterns.

### Pattern area

| Control | Description |
|---|---|
| **Pattern** | Pattern playback on/off. When off, the device keeps time but sends no notes, which is useful for muting a part in sync. |
| **1–8** | Select a pattern in the current bank. While playing, the change waits for the next bar, and the waiting pattern blinks. |
| **A B C D** | Choose a bank. Pick the bank first, then the pattern number. |
| **STEPS** | Pattern length, 1–64. Steps past the length are kept, just not played. |
| **Tie** | Long-note mode. See [Long notes](#long-notes-tie). |
| **RESOLUTION** | How long one step is: 1/2, 1/4, 1/8, 1/16, 1/32, 1/64 and 1/128, plus triplet versions (T). |
| **Shuffle** | Swing on/off for this pattern. |
| **SHUFFLE AMT** | How much every second step is delayed, shared by all patterns of the device. 0 % is straight and 100 % is a half-step delay. |
| **EDIT STEPS** | Which 16 steps you see: 1–16, 17–32, 33–48 or 49–64. Pages past the length are dimmed but can still be edited. |
| **DYNAMIC** | Velocity level for new steps: Hard, Medium or Soft. |
| **Flam** | When lit, new steps get a flam. |
| **FLAM TIME** | Delay between the grace hit and the main hit, 1–80 ms. Several flams in a row sound like a roll. |
| **GATE** | Note length as a percentage of one step, 5–100 %. |
| **VELOCITY H / M / S** | The MIDI velocity sent for Hard, Medium and Soft steps. |

### Select row and notes

- The **Select** buttons (1–10) pick the lane you edit. Each button shows that lane's note, e.g. `1 C1`.
- **Clicking a Select button plays its note** (preview), so you can hear which sound it is.
- **NOTE** sets the selected lane's note. Use **+ / −**, or type:
  - a name: `A4`, `C#3`, `Db2`, `F-1` (middle C is **C3** = 60),
  - or a number: `36`.

  The new note is previewed. Default notes follow the General MIDI drum map: 36 kick, 38 snare, 42 closed hat, 46 open hat, 39 clap, 41 / 45 toms, 49 crash, 51 ride, 37 rim.

### Step grid

![Steps](images/steps-tie-flam.png)

| Action | Result |
|---|---|
| Click an empty step | Adds a hit with the selected **Dynamic** |
| **Shift**-click | Adds a **Hard** hit |
| **Option / Alt**-click | Adds a **Soft** hit |
| Click a step with the same dynamic | Removes it |
| Click a step with another dynamic | Changes its dynamic |
| Click and **drag** | Paints or erases across several steps |
| Click the **dot above a step** | Turns flam on or off for that step (drag works too) |

Colours: **amber** is Hard, **teal** is Medium and **dark teal** is Soft. The step that is playing has a **white frame**.

### Long notes (Tie)

Several steps can become **one long note**:

1. Turn on **Tie**, or just hold **Cmd** (macOS) / **Ctrl** (Windows/Linux) while you drag.
2. **Click the first step and drag to the right.** The note stretches to where you release, and stops before the next note in the lane.
3. **Click a long note to remove it** in Tie mode. In normal mode, clicking any part of it also removes it.

A long note is played **once** and held across the tied steps. **Gate** shortens only its last step, so use 100 % for a fully connected note. Long notes are kept by Shift, Alter, copy/paste, MIDI export and saving.

### Edit… menu

| Item | Description |
|---|---|
| Copy / Paste Pattern | Copy the current pattern, then paste it into another pattern or another device |
| Clear Pattern | Removes every step, keeping length and resolution |
| Shift Pattern Left / Right | Rotates all lanes by one step within the length |
| Randomize Pattern | New random steps in all lanes |
| Alter Pattern | Moves the existing notes to new positions, with long notes kept whole |
| Shift / Randomize / Alter **Lane** | The same, but only for the selected lane |

### MIDI export

- **Save .mid** writes the current pattern as a one-loop MIDI file, with shuffle, flams and long notes, at the current tempo.
- **Drag MIDI**: drag this box into your DAW or Finder / Explorer to drop the pattern as a `.mid` file.

---

## Projects and saving

There are two ways your work is kept:

1. **Inside the host project (plugin).** When SuperPattern runs as a plugin, the host saves the complete rack (devices, patterns, routing) with its own song. Reopening the song restores it, and no files are needed.
2. **`.superpattern` project files.** These work in the standalone app and in plugins:
   - **PROJECT ▾ → Save / Save as…** writes the rack, patterns, BPM, SYNC state and preview settings. MIDI port choices are not saved in project files, because they belong to each computer.
   - **Open…** or a **recent project** replaces the rack with the file's contents.
   - **New project** empties the rack, after asking.
   - The **recent list** keeps the last **20** projects, newest first, and is shared by all SuperPattern windows. A missing file is removed from the list when you click it.

The standalone app also remembers its last state when you quit and restores it on the next launch.

> **Tip (standalone + MPC):** name the `.superpattern` file after your MPC song and keep it in the song's folder. Then the recent list shows which one belongs where.

---

## Settings

**⚙ Settings** in the toolbar:

| Option | Default |
|---|---|
| Play note when a Select button is clicked | On |
| Play note when the Note value changes | On |

Previews last about 300 ms, go to the device's channel, and work even while stopped. Both options are saved with the project.

---

## Mouse & keyboard reference

| Where | Gesture | Action |
|---|---|---|
| Step | Click / drag | Add or remove hits with the selected dynamic |
| Step | Shift-click | Hard hit |
| Step | Option/Alt-click | Soft hit |
| Step | Cmd/Ctrl-drag | Draw a long note (tie) |
| Dot above step | Click / drag | Flam on/off |
| Device name | Double-click | Rename |
| Device header | Double-click | Collapse / expand |
| BPM / Note fields | Double-click | Type a value |

---

## FAQ

**Nothing plays.**
Check that **MIDI OUT** is set, that the receiving track listens to that port and to the device's **CH**, and that the device isn't **BYPASS**ed or muted with **Pattern**. Press **RUN** on the device to test it without the host.

**It only plays when I press RUN, not with my host's Play.**
Your host probably doesn't send transport to plugins (MPC Beats doesn't). Use MIDI clock: set the host to send **MIDI Clock** to a port and choose that port in **SYNC IN**. See [MPC_BEATS.md](MPC_BEATS.md).

**Notes play twice.**
**To host** is on and you also use a MIDI port that leads to the same track. Turn one of them off.

**The note I typed jumped to another note.**
Names use **middle C = C3**. `C4` is 72, not 60. You can always type the number instead.

**Can two lanes go to two different instruments?**
A device has one MIDI channel. Use two devices on two channels, one per instrument.

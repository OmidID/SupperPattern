# SuperPattern

A MIDI-only drum pattern step sequencer plugin (AU / VST3 / Standalone).
It makes no sound itself; it plays any instrument you route it to.

![screenshot](docs/screenshot.png)

## The rack

SuperPattern starts as an empty rack. Click **+ ADD DEVICE** to add devices. Each new device goes to the bottom and is named *Pattern 1*, *Pattern 2*, and so on. Double-click a name to rename it.

Every device has a header with these controls:

- **▼ / ▶** collapses the device to a single line or expands it again. A collapsed device shows its pattern, length, resolution and a mini step view. Double-clicking the header also toggles it.
- **CH**: the MIDI channel this device plays on.
- **RUN** runs only this device while the transport is stopped. It lights whenever the device is playing.
- **BYPASS** turns the device completely off.
- **▲ ▼** moves the device up or down, and **✕** removes it.

### Toolbar

- **PROJECT ▾**: New, Open…, Save, Save as…, and a list of the **20 most recent projects**. Projects are `.superpattern` files and hold the rack, the patterns, the BPM and the preview settings. The current project name appears next to the button.
  The host also saves the whole rack with its own project, so reopening an MPC project brings back its rack without opening any file. The link to the `.superpattern` file is saved too.

- **PLAY ALL / STOP ALL** start or stop every device together. STOP ALL also stops devices that were started with RUN.
- **SYNC**, when on, follows MIDI clock (SYNC IN) or the host. When off, the plugin uses its own **BPM** and the PLAY / STOP buttons.
- **MIDI OUT**, **SYNC IN** and **To host** set the routing (see below).
- **Collapse all** and **Expand all** fold or unfold every device.
- **⚙ Settings** turns note preview on or off. There are two previews: one plays the note when you click a Select button, the other when the Note value changes.

## Drum Pattern Sequencer (device)

- 10 lanes (**Select**). Each lane has its own note. The device has one MIDI channel.
  You can type a note name such as `A4`, `C#3` or `Bb2` (middle C = C3) or a number into **Note**.
- 1–64 steps per pattern, edited in pages of 16 (**Edit Steps**).
- 32 patterns: banks **A–D** × patterns **1–8**. While playing, a pattern change happens on the next bar.
- **Resolution** from 1/2 to 1/128, including triplets.
- **Dynamic** sets three velocity levels: Hard, Medium and Soft, each with its own velocity value. Shift-click enters Hard, Option-click enters Soft, and click-drag paints steps.
- **Tie** makes long notes. Turn on Tie, click a step and drag to the right: those steps become one note. Click a long note to remove it. Holding Cmd while dragging does the same without the button. The note lasts for all tied steps; **Gate** shortens only the last one.
- **Shuffle**, **Flam** (with flam time) and **Gate**.
- The **Edit…** menu has copy, paste, clear, shift, randomize and alter. **Save .mid** and **Drag MIDI** export the current pattern.

## Adding a new device type

1. Engine: subclass `sp::Device` (`Source/Device.h`) and implement `render()`, plus `saveState()` / `loadState()`.
2. Panel: subclass `sp::ui::DeviceBody` (`Source/UI/DeviceComponent.h`).
3. Register the engine in `Source/DeviceRegistry.cpp` and the panel in `Source/UI/DeviceUIRegistry.cpp`.

The generic header (name, channel, run, bypass, collapse), the transport, the MIDI outputs and save/load are shared by all device types.
See `DrumSequencer` and `DrumSequencerUI` for a complete example.

## MIDI output

Choose where the notes go with **MIDI OUT**:

- **IAC Driver Bus** (recommended on macOS, and the right choice for MPC Beats). This is a system MIDI port, so every app sees it.
- **SuperPattern Out (virtual)**: the plugin's own port. Some hosts, MPC Beats included, cannot see ports created inside their own process.
- **Also to host**: the plugin's own MIDI output. In MPC this always goes to the *selected* track, so keep it off there.

## Build (macOS, Apple Silicon)

```bash
brew install cmake        # if needed (Xcode / command line tools required)
./build_mac.sh
```

The build downloads JUCE 8 automatically and installs the plugins to
`~/Library/Audio/Plug-Ins/{VST3,Components}`.

## Using it in MPC Beats

1. **Enable the IAC bus (once):** open *Audio MIDI Setup* → *Window → Show MIDI Studio*, double-click **IAC Driver**, tick **Device is online** and apply. Restart MPC Beats.
2. In MPC Beats go to **Preferences → MIDI/Sync**. Next to **IAC Driver Bus 1**, turn **GLOBAL** off and **TRACK** on.
3. MPC Beats does not tell plugins when it plays, so SuperPattern follows **MIDI clock**. In the same Preferences page:
   - next to *IAC Driver Bus 1* under **Output Ports**, turn **SYNC** on,
   - set **Sync Send → Sync Output** to **MIDI Clock**.
4. Load **SuperPattern** on a plugin track. Set **MIDI OUT** and **SYNC IN** to *IAC Driver Bus 1*, and turn **To host** off.
5. On each instrument track:
   - set **Input Port** to *IAC Driver Bus 1*,
   - set **Input Ch** to the channel of the lanes that should play it (for example, 10 for drums and 2 for bass),
   - set **Monitor** to **MERGE** so the track receives even when it is not selected.

To send different lanes to different instruments, give each lane its own MIDI channel. You can also load several SuperPattern instances, each on its own channel.

## License

This project uses [JUCE](https://juce.com). JUCE 8 is available under AGPLv3 or a commercial license.
If you publish this source openly, release it under AGPLv3, or get a JUCE license.

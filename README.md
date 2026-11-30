# SuperPattern

A MIDI-only drum pattern step sequencer plugin (AU / VST3 / Standalone).
It makes no sound itself; it plays any instrument you route it to.

![screenshot](docs/screenshot.png)

## Features

- 10 lanes (**Select**). Each lane has its own MIDI note and channel.
- 1–64 steps per pattern, edited in pages of 16 (**Edit Steps**).
- 32 patterns: banks **A–D** × patterns **1–8**. While playing, a pattern change happens on the next bar.
- **Resolution** from 1/2 to 1/128, including triplets.
- **Dynamic** sets three velocity levels: Hard, Medium and Soft. Each level's velocity value can be changed.
  - Click to enter a step with the selected dynamic. Shift-click enters Hard, Option-click enters Soft. Click-drag paints steps.
- **Shuffle** is set per pattern, with a global amount knob.
- **Flam**: turn on the Flam button to add flam to new steps, or click the small dot above any step. Flam time is set in ms.
- **Gate** sets the note length.
- **Run** plays on an internal clock when the host is stopped. Otherwise the sequencer follows the host's transport and tempo.
- **Pattern** button mutes playback and **Enable Pattern Section** bypasses the sequencer.
- **Edit…** menu: copy, paste, clear, shift left/right, randomize and alter, for the whole pattern or the selected lane.
- **Save .mid** and **Drag MIDI** export the current pattern as a MIDI file.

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

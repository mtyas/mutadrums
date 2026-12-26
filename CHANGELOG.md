# Changelog

## 2.3.0

- **Preset browser.** Favourites, last used and your own presets have groups; a click loads; Random; rename; a deleted preset goes to the bin. The arrows stay within the chosen group.
- Projects find their preset by its name, so saving or deleting others no longer changes which one is shown.
- Undo straight after a change takes back that change.

## 2.2.0

- **Step page.** Four patterns (A to D) of eight lanes. Each lane has its own length of up to 64 steps, and each step has its own level, ratchet, chance and delay. Edits can be undone and are saved with the project.
- **Capture.** Keep the last 1, 2 or 4 bars that Topo and Chance played as a pattern you can edit. **LOCK** plays that pattern in place of the generators.
- **Drag MIDI.** Drag the last bars into your DAW as a MIDI clip, with each voice on its own note. Click the tile to choose the number of bars or to save a file.
- **Fill.** A switch, which can be automated, for busier patterns. On a locked pattern it plays the generators on top.
- **Your own samples.** Drop a WAV, AIFF, FLAC, OGG or MP3 file on a pad, or use **LOAD** on the VOICE page. The sample plays in place of the engine and is saved inside projects and presets.
- **Flam.** Each voice can play a soft stroke up to 60 ms before the main hit.
- **Master section.** Glue compression, saturation, and ducking: one channel, usually the kick, pushes the others down on every hit.
- **Morph.** Store a second version of the kit and move between the two with one knob. It can be automated.
- **Pictures you can drag.** The VOICE page draws one hit of the selected voice with its own engine; drag it for Decay and Tune. The drive, the compressor, the echoes and the reverb tail can be dragged too, like the EQ.
- **Clearer controls.** Calmer colours, values you can click and type, a right-click menu on every knob, fine steps with Shift, and percentages that can also be typed in your DAW. The window size is saved with the project.
- **Lighter on the CPU.** Silent voices and effects rest.
- **Tests.** Build with `-DMUTADRUMS_BUILD_TESTS=ON` and run `MutadrumsTests`.

## 2.1.0: Mutadrums

First public release, under the new name.

- **Renamed to Mutadrums by mtyas.** New plugin IDs (CLAP `com.mtyas.mutadrums`), so it installs alongside the old *MutableDrums* build instead of replacing it. User presets are copied over from the old folder automatically.
- **Interactive EQ.** Drag the L / M / H points on the EQ curve to set frequency and gain. Mouse wheel on M sets Q; double-click resets gain.
- **Smoother EQ.** Coefficients glide over about 30 ms instead of jumping once per audio block, so sweeps and automation don't zipper. The curve redraws as soon as a value changes, instead of lagging behind the knobs.
- **Separate outputs.** Seven extra stereo outputs (Out 2–8). Each voice has an Output selector on the VOICE page and the mixer. Disabled outputs fall back to Main.
- **Init Kit preset.** A plain eight-voice kit with no processing, as the first preset.
- **New names for the parts.** Following Mutable Instruments' guidelines for derivative works, the pattern generators are now **Topo** (after Grids) and **Chance** (after Marbles), and the drum engines no longer carry the Plaits / Braids names. Parameter IDs are unchanged, so sessions and presets still load.
- **About page.** A built-in guide to every section, with credits and licence.
- **Licensed under GPL-3.0-or-later**, with documentation for GitHub.

## 2.0: GUI and engine redesign

- **Reverb rewritten.** It's now an 8-line feedback delay network with a Householder matrix, and the decay is set from a real RT60 (0.3–12 s). Because of how it's built it can't run away into feedback. The old tank had roughly +38 dB of internal gain and saturation. Pre-delay also works properly now.
- **Delay rewritten.** Ping-pong now actually bounces. Filtering and saturation sit inside the feedback loop, so each repeat gets darker. Changing the time or division crossfades instead of pitch-warping, and wow is subtle and controlled by **Tape**.
- **Modulation rewritten.** The two overlapping "legacy" slot systems are replaced by 3 clean slots per voice that hold their value for each hit. Timbre and Morph are merged into one **Character** knob.
- **Sequencer fixes.** Swing, Marbles Rate and Marbles Jitter now do something. The clock locks to the host position (no drift), and Euclidean lanes are bar-aligned.
- **Engine pitch fixes.** Each engine now has its own base pitch.
- **MIDI fix.** Before, every voice also answered note 36.
- **Smoother, cheaper processing.** Smoothing on faders, pan and returns, a short fade on choke instead of a click, and pitch is calculated once per change instead of every sample.
- **Thread-safe parameters.** All parameters go through `AudioProcessorValueTreeState`.
- **Compatibility.** Old sessions (JSON state) and old user presets still load and are converted automatically.

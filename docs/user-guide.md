# Mutadrums user guide

[← Back to README](../README.md)

- [Overview](#overview)
- [Header](#header)
- [Topo: pattern generator](#topo-pattern-generator)
- [Chance: random generator](#chance-random-generator)
- [Pads](#pads)
- [VOICE page](#voice-page)
- [Modulation](#modulation)
- [Channel strip: EQ, drive, compressor](#channel-strip-eq-drive-compressor)
- [MIXER page](#mixer-page)
- [EFFECTS page](#effects-page)
- [STEPS page](#steps-page-locked-patterns)
- [MIDI](#midi)
- [Tips and shortcuts](#tips-and-shortcuts)

---

## Overview

![VOICE page](images/voice-page.png)

Mutadrums has eight voices. Each voice has:

1. a **trigger**: what makes it play (a Topo lane, a Chance gate, or only MIDI and the pad),
2. an **engine**: what it sounds like (one of 12 drum models),
3. a **channel strip**: EQ, drive, compressor, level, pan, delay and reverb sends, and an output.

The left of the window holds the two pattern generators. The right holds the pads and four pages: **VOICE**, **MIXER**, **EFFECTS** and **STEPS**.

The window is resizable from its bottom-right corner, and the whole layout scales. The size is saved with your project.

### Knobs and pictures

- Drag a knob up or down. Hold **Shift** for fine steps and **double-click** to reset it.
- Every knob shows its value. **Click the value** to type one, or **right-click** the knob to type or reset it.
- The pictures on the VOICE and EFFECTS pages are drawn from the settings, and you can **drag in them**. Shift and double-click work there too.

## Header

| Control | What it does |
|---|---|
| **◀ / ▶** | Previous / next preset of the group chosen in the browser |
| **Preset name** | Opens the preset browser (categories, favourites, last used, search, random, rename, delete) |
| **Save** | Saves the current sound as a user preset |
| **Undo / Redo** | Undo or redo any change, including preset loads |
| **About** | Built-in guide, credits and licence |
| **RUNNING / STOPPED** | Starts and stops the sequencer. With Host Sync on it shows **ARMED** until the DAW plays. |
| **HOST SYNC** | On: follow the DAW's tempo and transport. Off: run freely at the internal BPM. |
| **BPM** | Internal tempo. Drag it, or double-click to type a value. Shows the host tempo while synced. |
| **MASTER** | Output volume of the Main output, with a stereo meter |

## Topo: pattern generator

Topo decides when the kick (**BD**), snare (**SD**) and hats (**HH**) play.

- **Map XY pad.** Every point on the map is a drum pattern, and neighbouring points are related. Drag slowly to morph one groove into another. A teal ring shows where Chance modulation is currently pushing the map.
- **Density BD / SD / HH.** How busy each lane is. Low settings keep only the strongest hits.
- **Chaos.** Adds random variations on top of the pattern.
- **Swing.** Delays every second 16th note.
- **32-step preview.** Shows exactly what will play. Accents are drawn brighter.
- **Euclidean mode.** Each lane instead spreads its hits evenly across its own **Length** (1 to 32 steps), and Density sets how many hits.

## Chance: random generator

Chance produces three random **gate** streams (**t1, t2, t3**) and three random **voltages** (**X1, X2, X3**).

| Control | What it does |
|---|---|
| **Model** | *Coin Toss* (independent random gates), *Polyrhythm* (related divisions) or *Drums* (kick/snare/hat-like roles) |
| **Rate** | Clock speed relative to 16th notes, from ¼× to 4× |
| **Jitter** | Humanises timing by randomly delaying hits |
| **Bias** | Below 50% favours t1, above 50% favours t3; it also skews the X voltages low or high |
| **Déjà Vu** | 0% = always new; higher values repeat the recent loop more often |
| **Loop** | Length of the Déjà-Vu loop, 1 to 16 steps |

**Chance modulates Topo:** *X1 › Map X*, *X2 › Map Y*, *X3 › Chaos* and *t1 › Density* let the random voltages move the Topo map, so the groove wanders on its own.

## Pads

One pad per voice. Click a pad to **select** it and **hear** it. Each pad shows the engine, the trigger source, a hit light, and **M**ute / **S**olo buttons.

## VOICE page

Everything about the selected voice.

The **picture of the hit** is made by the voice's own engine with its current settings. Drag it sideways for **Decay** and up or down for **Tune**.

| Control | What it does |
|---|---|
| **Engine** | The sound model (see the table below) |
| **Trigger** | *Topo BD/SD/HH*, *Chance t1/t2/t3* or *MIDI / pad only* |
| **Choke** | Voices in the same group cut each other off, e.g. closed hat stops open hat |
| **MIDI note** | The note that plays this voice |
| **Tune** | Pitch, ±36 semitones |
| **Decay** | Length of the sound |
| **Tone / Character** | Engine-specific; their labels change with the engine |
| **Flam** | A soft stroke first, then the main hit this much later (up to 60 ms). Off at 0. |
| **SAMPLE / LOAD** | Your own sample in place of the engine (see [Samples](#samples)) |
| **Output panel** | Level, pan, delay send, reverb send, and the **Output** selector (see [Separate outputs](separate-outputs.md)) |

### Engines

| Engine | Tone | Character | Sound |
|---|---|---|---|
| Analog Kick | Tone | Drive | Bridged-T resonator with pitch dive (808 style) |
| Synth Kick | Click | Drive | Swept sine with click (909 style) |
| Analog Snare | Noise Tone | Snappy | Twin resonant shells and noise (808 style) |
| Synth Snare | Noise Tone | Snappy | Swept oscillators and noise (909 style) |
| Closed Hat | Colour | Noise | Metallic square-wave cluster, short |
| Open Hat | Colour | Noise | Metallic cluster, long. Choke it with the closed hat. |
| Modal Resonator | Brightness | Inharmonic | Woodblock → tom → bell as Inharmonic rises |
| Clap | Body | Spread | Multi-burst handclap |
| Pulse Kick | Tone | Drive | Pulse-excited resonator kick |
| Resonant Snare | Noise Tone | Snappy | Dual resonators and noise |
| Metal Cymbal | Colour | Noise | Six detuned metallic oscillators |
| Additive Bell | Brightness | Inharmonic | Additive inharmonic partials |

### Samples

Drop an audio file on a pad or on the VOICE page, or press **LOAD**. Mutadrums reads WAV, AIFF, FLAC, OGG and MP3, uses the first 20 seconds, and mixes stereo down to mono, because every channel is mono until its pan knob.

- **Tune** changes the speed and pitch together.
- **Decay** at 100% plays the sample to its end. Lower values fade it out sooner.
- **Tone** cuts highs below 50% and lows above it.
- **Start** skips into the sample. Modulate it with *Random* so no two hits are the same.

**SAMPLE** switches between the sample and the engine. The audio is stored inside your project and presets, so they don't need the original file.

## Modulation

Each voice has three slots: **Source → Destination × Amount**.

- **Sources:** Chance X1–X3, Velocity (softer hits move the destination), Random (a new value per hit), LFO (one global, tempo-synced LFO: Sine, Triangle, Ramp Up/Down, Square, S&H, 1/16 to 8 bars), Bar Ramp (rises across each bar).
- **Destinations:** Tune (±24 st), Decay, Tone, Character, Level (±24 dB), Pan.

Sources are **sampled once per hit**, so every hit gets its own variation and nothing jumps in the middle of a decaying sound. A teal ring on a knob shows the modulation the last hit received.

## Channel strip: EQ, drive, compressor

### EQ

A low shelf, a peaking mid and a high shelf.

- **Drag the L, M and H points** on the curve to set a band's frequency (left/right) and gain (up/down) together.
- **Mouse wheel over M** changes the mid band's Q (width).
- **Double-click a point** to reset its gain to 0 dB.
- The knobs underneath do the same job and show exact values.
- Changes glide over about 30 ms in the audio, so sweeping or automating a band doesn't zipper. The curve redraws as soon as a value changes, including from automation.

### Drive

**Tape** (smooth, odd harmonics), **Tube** (asymmetric, even harmonics) or **Clip** (hard and punchy). **Tone** darkens below 50% and adds presence above it. **Trim** compensates the level. The picture shows what Drive does to a plain wave: drag up for more Drive and sideways for its Tone.

### Compressor

Threshold, ratio, attack, release and makeup gain, with a gain-reduction meter. It is off by default; switch it on with its **ON** chip. The picture shows the level in against the level out, with a bright dot for the drum that plays now: drag sideways for the threshold, and down for a higher ratio.

## MIXER page

![MIXER page](images/mixer-page.png)

All eight channels side by side. Each strip has **EQ / DRV / CMP** insert switches, Delay and Reverb sends, pan, a fader with meter, an **Output** selector, and mute / solo. Click a strip to select that voice. On the right are the **Delay return**, **Reverb return** and **Master** faders.

## EFFECTS page

![EFFECTS page](images/effects-page.png)

- **Delay:** tempo-synced divisions or free time in ms, Feedback, Tone, Ping-Pong (how much the echoes bounce left and right) and Tape (wow and warmth). Filtering sits inside the feedback loop, so each repeat gets darker.
- **Reverb:** an 8-line feedback delay network. **Decay** is set as a real RT60 (0.3–12 s), plus Brightness, Pre-delay and Width. It cannot run away into feedback.

Both have a picture you can drag. In the echoes, drag up or down for the feedback and sideways for how far they bounce left and right. In the reverb tail, drag sideways for the decay and up or down for the brightness.

- **Master:** works on everything that plays through the Main output. **Glue** compresses the whole kit gently and makes up the level. **Drive** rounds the peaks.
- **Duck:** each hit on the **Duck by** channel, usually the kick, pushes the other channels and the effects down, and **Release** sets how long they take to come back. It works even when that channel is muted, so a silent channel can pump the rest.

### Morph

Two versions of a kit on one knob:

1. Press **Set target** to remember the knobs as they are.
2. Change the sound. At **Morph** 0% you hear the knobs, at 100% the target.
3. Automate Morph for builds, breakdowns and slow changes.

**Swap** exchanges the two and **Clear** forgets the target. Every knob takes part except tempo and master volume. Engines, triggers, notes and switches don't change. The target is saved in projects and presets.

## STEPS page: locked patterns

![STEPS page](images/steps-page.png)

Topo and Chance never stop inventing. When they play something you want to keep, press **1 bar**, **2 bars** or **4 bars** next to CAPTURE LAST. The hits you just heard go into the current pattern (A to D), and **LOCK** turns on so the pattern plays in place of the generators. Press LOCK again to go back to them.

- **Click** an empty step for a hit, or a hit to remove it. **Drag up or down** for its level, or sideways to paint.
- **Right-click** a hit for ratchets (up to four hits in the step), chance and delay.
- **STEPS** sets the length of each lane, from 1 to 64. Lanes of different lengths drift against each other.
- **FOLLOW** shows the bar that is playing.
- **FILL** makes the generators busier. On a locked pattern it plays them on top. Automate it for the end of a phrase.

Patterns are saved with your project, not with presets, so you can try other kits on the same pattern.

### Drag MIDI

Drag the **DRAG MIDI** tile into your DAW to drop the last bars as a MIDI clip, with each voice on its own note. Click the tile to choose the number of bars or to save a `.mid` file.

## MIDI

Each voice answers its own MIDI note. The defaults follow General MIDI:

| Voice | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Note | 36 C1 | 38 D1 | 42 F#1 | 46 A#1 | 39 D#1 | 45 A1 | 48 C2 | 49 C#2 |

MIDI notes and pad clicks always play a voice, whatever its trigger, and MIDI is sample-accurate. Velocity sets the hit level and can also be a modulation source.

## Tips and shortcuts

- **Double-click** any knob to reset it, hold **Shift** to turn it finely, and **click its value** to type one.
- **Ctrl/Cmd + Z** undoes, **Ctrl/Cmd + Shift + Z** or **Ctrl + Y** redoes.
- Hover over anything for a tooltip.
- Start from the **Init Kit** preset for a blank kit, or from a factory preset in a style you like.
- For a hat that never repeats, set a hat voice's trigger to **Chance t2**, raise **Jitter** a little, and add **Random → Decay**.

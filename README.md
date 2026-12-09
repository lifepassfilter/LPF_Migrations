# Migrations — spatialiser, Doppler paths and sound swarms, from stereo to 64 channels

A JUCE plugin (VST3 / AU / Standalone) that places and moves your sound around the listener,
with **Doppler, distance and a virtual room**, and turns it into a **swarm of up to 256 copies**
that fly like a flock, walk like a crowd or buzz like insects. Output goes from stereo and
binaural headphones up to **64 channels**: rings, domes, 5.1 to 9.1.6, Ambisonics up to 7th order,
or your own speaker layout.

By **Life Pass Filter** — [lifepassfilter.com](https://lifepassfilter.com).
In your host it appears as **Migrations (Life Pass Filter)**.

![Scene](screenshot-scene.png)

Version 0.5: **up to 16 inputs as 16 sources**, a swarm that **follows its sources**, a **stadium crowd**, **recorded gestures** and **speeds in bars**, a **3D view**, **your own speakers**, **absurd speeds** and a **modulation matrix** (16 LFOs, 16 slots). See *Not built yet* at the end.

## Download

Every push to `main` builds Windows and macOS on GitHub Actions and publishes a release:
[latest release](../../releases/latest).

- `LPF-Migrations-Windows.zip`: `Migrations.vst3` and the standalone `Migrations.exe`
- `LPF-Migrations-macOS.zip`: VST3, AU (`.component`) and standalone `.app`, universal (Apple Silicon + Intel)

## Install

The binaries are not signed.

**Windows**
1. Right-click the zip → *Properties* → tick *Unblock* → OK, then extract.
2. Copy `Migrations.vst3` to `C:\Program Files\Common Files\VST3\`.
3. In Reaper: *Options → Preferences → Plug-ins → VST → Re-scan*.

**macOS**
1. Copy the `.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and the `.component` to `~/Library/Audio/Plug-Ins/Components/`.
2. Remove the quarantine flag:
   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Migrations.vst3"
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Migrations.component"
   ```
3. Rescan plugins in your host.

**Channels in Reaper:** set the track to the number of channels the format needs
(*Route → Track channels*). The plugin's outputs 1-64 go straight to the track channels.
The *Output & Safety* view tells you how many channels the format needs and warns you when the track is too narrow.

## The four views

### Scene — 16 sources, a formation, paths

![Scene](screenshot-scene.png)

- **Inputs and sources**: Migrations has 16 inputs. Each input is a numbered **source** (by default input 1 = source 1, and so on).
  *Inputs...* switches to one source per stereo pair (1-2, 3-4...) or puts the mix of all inputs in source 1. Every source can
  also pick any input, a pair or the mix. A source takes part only once its input has sound, so a stereo track gives two sources.
  In Reaper, set the track to the number of channels you feed in (up to 16).
- **The strip** at the top: *ALL* (the formation and the shared settings) and sources 1 to 16, with their colour, number and input
  (dimmed when silent or off, M = muted, S = solo). `[` and `]` step through them.
- **Formation** (default: *Circle* around you): the playing sources share a *Circle*, a *Line*, a *Grid* or a *Random swarm*
  with a *Radius*, *Rotation* (turns per second, either way: the first half of each side of the slider covers 0 to 2,
  the rest goes up to 150 turns per second, an audio-rate spin), *Spread*, *Height* and *Wobble*. Its centre is *Around you*, or
  *On the path*: placed anywhere, or moving on *Orbit*, *Pass-by*, *Figure 8*, *Random walk*, *Drawn* or *Gesture*, at a speed in m/s
  (0 to 3000 m/s: half the slider covers 0 to 60, the rest is for absurd speeds)
  (or in bars, see *Timing*). *Off* lets every source go its own way.
- **Gesture** (path mode): record a movement with the mouse and the source replays it with your timing. Press *Record gesture*
  (or **R** in the scene), then hold the mouse button and move; release to stop. *Starts*: *On host play* (default: the
  recording waits for the host to play and the gesture is tied to the song position, so it comes back at the same bar) or
  *On click*. *Snap to bars* stretches it to whole bars so it loops on the bar line; *Loop*, *Ping-pong*, *Smooth* (removes
  the small shakes) and *Playback rate* (x 1/4 to x 4). The trace shows a dot on every beat: they bunch up where you moved
  slowly. Each source (and the formation centre) keeps its own gesture, saved with the session.
- **Timing**: *Speed in bars* sets path speeds from the host tempo instead of metres per second: one trip along a path
  takes *Sync cycle* bars, and the formation makes one turn every *Formation turn* bars (*Reverse*: the other way). When the
  host is stopped, everything keeps moving at the tempo.
- **Each source**: input, level, width, mute / solo, its *Offset* (its place in the formation, also by dragging it), and
  *Follows formation*. Untick it and the source has its own position and path (free, orbit, pass-by, figure 8, random walk, drawn)
  with its own speed: one source can fly past while the others turn around you.
- **Views**: *Top*, *3D*, *Front* and *Side*. The scene opens in 3D by itself when the output can place sounds in height
  (Ambisonics, binaural, 5.1.4 / 7.1.4 / 9.1.6, domes, your own layouts with height), in Top otherwise; you can switch at any
  time, and the choice is saved with the session.
  - **Top**: you are in the middle, front is up. Click a source to select it; drag it (its place in the formation, or its own
    position); Alt-drag (or right-drag) for height; mouse wheel for distance. Arrow keys and Page Up / Page Down also work.
    The squares are the speakers of the current output format (filled ones are below ear level). The strip below shows the
    height of the selection.
  - **3D**: the speakers (violet above ear level), a dome when the output has height, and every source with a stem down to
    its shadow on the floor; the selected one also shows its elevation as an arc. Drag moves a source on the floor at its
    height, Shift-drag raises or lowers it, right-drag turns the view, double-click on empty space resets it.
  - **Front / Side**: elevations seen from behind the listener or from the right: drag moves sideways (or forwards) and up / down.
- **Sound**: every source is read from a delay line whose length follows its distance (343 m/s), so moving sources change pitch
  exactly as they would in air; *Doppler amount* scales this. *Air* darkens far sounds, *Distance law* sets how fast the level falls
  (1 = natural), *Occlusion* muffles, *Focus* blurs the direction, *Near-field* adds low end closer than 1 m. A jump (transport move,
  path change) fades out and in instead of sweeping the pitch. *Doppler range*: *Safe* keeps the pitch between x0.25 and x4,
  *Wild* lets it go from x0.05 to x20 for extreme speeds. At extreme speeds (or with tempo sync, gestures or modulation) the
  position smoothing steps aside so fast movements stay fast.
- **Room**: a shoe-box room around you gives six early reflections (walls, floor, ceiling) placed in space, plus a
  16-line feedback delay network for the diffuse tail, spread over every output. Presets: dry, small room, studio,
  medium and large hall, cathedral, forest, open field, stadium.

### Swarm — crowds, flocks, insects, stadiums

![Swarm](screenshot-swarm.png)

- Up to **256 agents** copy your sources. Each agent has its own direction, distance, Doppler pitch, air absorption, delay,
  detune and level, and is drawn in the colour of the source it copies.
- **Swarm: Mixed or Per source**
  - *Mixed* (default): one flock shared by all the sources. It goes where the sources go (its centre is the middle of the playing
    sources) and each voice leans towards the source it copies, so a moving source pulls its voices with it.
  - *Per source*: each source has its own swarm round it, following it, reading only its own input, flocking only with its own voices.
    In a stadium, each source fills its own part of the stands (source 1 on the left), for example home and away supporters.
  - *Per source* rows (one per playing source): *voices* (the source's share of the agents, in both modes) and *level*
    (its voices' level in the swarm).
- **Hear the sources** (off by default): with the swarm on, you hear the swarm only; tick it to hear the sources too.
  *Swarm level* goes from -24 to +24 dB; the level is already balanced for the number of agents.
- The panel shows only what applies: *Flocking* for a flock, *Stadium* and *Crowd* for a stadium.
- **Behaviours**: Murmuration (a starling flock), Crowd, Stadium, Insects, Rain, Choir set every swarm control to a starting point.
- **Layout: Flock** — boids: *Cohesion* (stay together), *Separation* (keep apart), *Alignment* (fly the same way),
  *Wander* (free movement), *Attraction* (follow the sources), *Height* (flat layer to full 3D), *Spread* (size in metres).
- **Layout: Stadium** — the agents sit still on the *Tiers* (1 to 4) of an oval bowl of the chosen *Size* (40 to 400 m), all
  around you, *On the pitch* or *In the stands*. Each voice arrives with its own delay, level and loss of highs: that spread is what
  makes a crowd sound huge. The level is set from the nearest seats, so the bowl is not lost in distance; *In the stands*, it is matched so the whole crowd keeps the same level as from the pitch. The *Stadium* room preset adds
  the far stands' echo and a long, dark tail.
- **Crowd**: the *Mass layer* adds thousands more people as a diffuse roar (32 streams placed round the bowl, each reading long,
  overlapping passages of 0.5 to 2 s from the last seconds of the input, only where it has sound, each with its own fixed detune); *Swell* makes the crowd rise and fall by itself (*Swell speed* in seconds); *Wave* runs a wave of
  excitement round the stadium every 8 seconds; *Chant sync* makes a share of the crowd sing together (less detune and delay).
  One sample of a few people shouting or clapping is enough.
- **Variation**: *Pitch jitter* (cents), *Time spread* (each agent plays a little later, up to 2 s), *Level spread*,
  *Density* (how many agents sound at once; below 100 % they speak in short calls of *Event length*).
- **Agents**: *Hear the sources* plays the sources themselves on top of the swarm; *Sources level* is their volume
  (it does not change the swarm).
- **Reading**: *Voices read* says how each voice reads your sources: *Live (same words)* — everyone plays what comes in,
  delayed and detuned — or *Grains (different words)* — each call picks another moment of the last seconds (the crowd mode).
  *Seed* fixes the random draw (places, delays, detunes, who speaks when): the same seed and settings give the same swarm, so renders repeat.

### Mod — 16 LFOs and a matrix

![Mod](screenshot-mod.png)

- **16 LFOs**: *Sine*, *Triangle*, *Saw up*, *Saw down*, *Square*, *Random S&H* (steps) and *Random smooth* (a drift);
  *Rate* 0.01 to 150 Hz, or *Sync to tempo* (1/32 to 32 bars, locked to the song position); *Phase*; *Smooth* (rounds corners
  and jumps); *Random* (speed and depth wander a little); *Bipolar* (both ways around the setting, or only adding);
  *Restart on play*. Each tile shows its LFO moving; the ones in use are orange.
- **Matrix, 16 slots**: *Source* (an LFO) > *Destination* > *Amount* (-100 to +100 %: 100 % is the destination's full swing,
  for example 180 degrees for an azimuth or 20 m for a distance). Destinations: formation (radius, rotation, spread, height,
  wobble), centre path (azimuth, elevation, distance, speed, path size), swarm (spread, speed, cohesion, separation, swell),
  sound (Doppler amount, focus), one source, or **all sources** (azimuth, elevation, distance, offset, speed, width, level).
- **Phase spread** (all sources): each playing source gets the LFO a little later (100 %: spread over one cycle), so one slot
  makes the whole formation ripple. A source in the formation turns (azimuth), moves in and out (distance) or lifts (elevation)
  around its place.
- The modulation is added on top of the settings: it never writes to the parameters or to your automation. A modulated slider
  shows an orange line from its setting to where the modulation takes it now. Everything is saved with the session.

### Output & Safety

![Output](screenshot-output.png)

| Group | Formats | Channels |
|---|---|---|
| Stereo and headphones | Stereo; Binaural (32 virtual speakers through a head model: time and level differences, head shadow, height and front/back tilt) | 2 |
| Rings | 4, 5, 6, 8, 12, 16, 24, 32, 48, 64 speakers (channel 1 at the front, or 1 and 2 either side of it) | 4 – 64 |
| Surround and Atmos beds | 5.1, 7.1, 5.1.4, 7.1.4, 9.1.6 (SMPTE / Dolby channel order; optional LFE feed) | 6 – 16 |
| Domes and spheres | Dome 16 / 8 / 4, Dome 32 / 20 / 12, Sphere 64 | 28, 64, 64 |
| Ambisonics | 1st to 7th order, AmbiX (ACN order, SN3D normalisation) | 4 – 64 |
| Your own speakers | Edit them in the plugin, or load a JSON layout (see below), up to 64 channels, with delay and level alignment | up to 64 |

Speaker layouts use VBAP (amplitude panning over speaker triangles). Domes get a hidden speaker below
(and above when there is none), shared out to their neighbours, so every direction works.
With Ambisonics, add your usual decoder after Migrations (binaural or speakers). If the track is narrower
than an Ambisonics format, you still get a valid lower order.

**Custom layouts**: *Load layout…* reads either

- Migrations JSON (example in `layouts/example-cube-8.json`):
  `{"name": "...", "speakers": [{"channel": 1, "az": -45, "el": 0, "distance": 2.0, "trim": 0, "name": "FL"}, {"channel": 9, "lfe": true}]}`
  (azimuth clockwise in degrees, 0 = front; `imaginary: true` for a virtual speaker whose signal is shared out), or
- an IEM AllRADecoder / SimpleDecoder layout file (`LoudspeakerLayout`, counter-clockwise azimuth, imaginary speakers and
  `Channel` numbers are read).

Speakers at different distances are time- and level-aligned to the farthest one. *Save layout…* writes the current layout.

![Your speakers](screenshot-speakers.png)

**Edit speakers…** opens your speakers in a table: output, name, azimuth, elevation, distance, LFE, a *Ping* (a short test noise
on that output, -18 dBFS) and remove. *+ Add speaker*, *+ Ring…* (4 to 24 at ear level, or a ring at +45 degrees), *+ Dome…*
(8 + 4, 12 + 6 + 1, 16 + 8 + 1, 8 + 8 + 4 + 1) and *Start from…* (the current output or any built-in speaker format) build it
quickly; *Import… / Export…* use the same JSON. The 3D preview shows the speakers and you can drag them (left / right turns,
up / down raises). A check tells you whether the layout works, whether it has height and how it is aligned.
*Apply to output* makes it the output (saved with the session). Delays and gains are set from the distances by default;
tick *Manual delay and gain per speaker* (hidden columns otherwise) to type them yourself (`delay_ms` and `trim` in the JSON).

**Safety** (same approach as Facet, Sediments and Conversations):

- **Ceiling**: a look-ahead limiter linked over all channels (64 samples, reported to the host as latency),
  then a soft clipper and a hard clamp: the output never goes above the ceiling.
- **NaN / Inf guard** (always on): bad input samples are ignored; if a number goes wrong inside, the block is silenced
  and the engine restarts cleanly with a fade-in. The status shows how many times it happened.
- **DC blocker**, **fade-in** (0.3 s on load and after a panic), smooth fades when you change the output format.
- **Doppler limits**: in *Safe* range the delay can change by at most 0.75 sample per sample (pitch between 0.25× and 4×);
  *Wild* allows 0.05× to 20×. Transport jumps fade instead of sweeping.
- **PANIC** (footer): fades every output to silence, clears the room and the swarm, then fades back in.
- **CPU guard**: if a block takes more than the set share of its time, the swarm plays fewer agents until things calm down.
- **Mute when the track is too narrow** (optional): silence instead of playing only the first channels.
- No memory is allocated on the audio thread. Layouts are built on the message thread and swapped safely.

## Interface & accessibility

"Observatory" look: dark and precise, cyan for space and speakers, orange for movement.
Accessibility comes first, with the same approach as Conversations, Sediments and Facet:

- **Display panel** (`Display` or **D**): 4 themes (Observatory dark, Daylight, High contrast, Night),
  3 palettes (cyan / orange — safe for red-green colour blindness —, blue / yellow, monochrome),
  fonts (Atkinson Hyperlegible, OpenDyslexic, system font), size 100 to 150 %, styled or plain headings,
  reduced motion, hints bar. Saved per user and shared by every Migrations window.
- **Colour is never the only cue**: sounds below ear level are hollow, speakers below are filled, toggles show a filled square,
  slider thumbs are squares, warnings are written in words.
- **Hints bar**: one plain sentence for the control under the mouse or keyboard focus.
- **Full keyboard control**: Tab / Shift+Tab; arrows adjust (Shift = fine); Page Up/Down; Home/End; 1, 2, 3 = views; [ ] = sources;
  H or F1 = help; D = display; Esc closes panels. The scene: arrows = direction and distance, Page Up/Down = height.
- **Screen readers**: every control has a title and a description; the scene describes where the sound is in words
  ("Sound 35 degrees right, 8.4 metres away, 12 degrees up").
- **Quick start** panel on first launch. **A / B** compare in the header.

Fonts (SIL Open Font License, see `licenses`): Atkinson Hyperlegible, OpenDyslexic, Space Grotesk.

**Reaper tip:** to use the keyboard shortcuts in the plugin window, enable *Send all keyboard input to plug-in*
in the FX window's `+` menu.

## Build from source

Windows: Visual Studio 2022 ("Desktop development with C++") and Git. macOS: Xcode and CMake.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release                # downloads JUCE 8.0.4
# or: cmake -B build -DJUCE_DIR=/path/to/JUCE
cmake --build build --config Release
```

The plugin ends up in `build/LPF_Migrations_artefacts/Release/`.

Offline test (formats and energy, VBAP and AmbiX conventions, Doppler pitch on a pass-by, binaural level difference,
the safety stage with +24 dB, NaN and Inf input, a 256-agent swarm in 64-channel Ambisonics, bit-identical results
whatever the block size, the room tail):

```bash
cmake -B build -DMIGR_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`MigrationsRenderTest --bench` prints a rough CPU breakdown. `-DMIGR_BUILD_SNAPSHOT=ON` builds a tool that renders
the three views to PNG.

## CPU

Measured on a slow cloud CPU, one core, 48 kHz: sources + room ≈ 7 %; 96 agents binaural ≈ 25 %; stadium (256 agents + mass layer) ≈ 30 %;
256 agents into 7th-order Ambisonics ≈ 47 %. A desktop CPU is usually 2 to 3 times faster.
Pitch jitter costs the most per agent (two moving read heads); *Per-agent Doppler* off and fewer agents save CPU.
The CPU guard thins the swarm automatically when needed.

## Not built yet (next versions)

- HRTF from SOFA files for the binaural output (v0.1 uses a head model), and a binaural monitor for every format.
- MIDI learn, preset browser, linked editing of several selected sources.
- A swarm from a folder of samples; agents with exact (non-bed) panning in Ambisonics.

## License

© 2026 Antoine Boucherikha (Life Pass Filter). Migrations is free software: you can redistribute it and/or modify it
under the terms of the GNU Affero General Public License, version 3 (see `LICENSE`). It comes with no warranty.

It is built with JUCE (used under AGPLv3) and other open-source components listed in `THIRD_PARTY_NOTICES.md`.
Every release zip includes these files.

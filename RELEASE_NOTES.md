## Vessel 1.1.0

Play the vessel. Ring it from another track. Two new materials.

### New

- **MIDI Tune.** Send MIDI to Vessel and play it. **Follow** tunes the vessel to the last note you play, and **Chord** makes the notes you hold together its modes, stacked up the octaves. The tuning holds after you let go, so it stays in key between phrases.
- **Note Strike.** Every MIDI note can strike the vessel, with its velocity, like a mallet. A strike rings it even on a silent track, so you can play Vessel as an instrument. A **STRIKE** pad strikes it at its current tuning.
- **Key input (sidechain).** **Ring From** lets the sidechain ring the vessel instead of, or with, your track. Your kick can ring a tuned bell on a pad, or your drums can ring the glass on a vocal. Key Gain sets its level, and the Envelope can follow it. A new **Key Input** modulation source follows the sidechain's level.
- **Two new materials.** **Steel** is a handpan or steel pan: a tuned fundamental, octave and twelfth that beat slowly. **Stone** is a struck stone slab: dry, hard and woody.
- **MIDI pads and MIDI Learn.** Notes play Seal, Shatter and Strike (C1, C#1 and D1 by default), held or toggled, on any channel or one. Right-click any knob or button for MIDI Learn. Your project saves both.
- **Preset browser** with search, categories and favorites. Right-click the preset name for a quick menu.
- **A/B Morph.** Glide every knob between A and B, and automate it for transitions.
- **20 new presets** (71 in total) in three new categories: **Steel & Stone**, **Playable** and **Key Rings**.
- A new **PLAY** page in the Pro view, a MIDI Tune and Ring From row in the Easy view, and ten material tiles.

### Improved

- Switching from a long, low ring into a high, bright vessel is now click-free: the ringing tail no longer jumps up in pitch with its full energy.
- Pour Me sometimes picks Steel or Stone.

### Your projects

All 51 earlier presets render sample for sample identically to 1.0.3, and earlier projects open with every new feature off. Because Vessel now has a sidechain and a MIDI input, **rescan your plugins once** after updating. Steel and Stone are added at the end of the Material list, so every project keeps its material. The one exception is DAW automation already drawn on Material: in a rare case it can land one step off, so check any such automation lane.

### Install

Download **Vessel-1.1.0-Windows-Setup.exe** below and run it. It installs the VST3, the CLAP and the standalone app, and replaces the earlier version in place. Then rescan plugins in your DAW.

## Vessel 1.0.3

A fix release: no more static when your DAW stops, seeks or loops.

### Fixed

- **The tails ring on through stop, seek and loop.** Hosts reset a plug-in at those moments, often while the vessel is still ringing (Serato Studio does this on every loop restart). Vessel used to clear its rings, echoes and tails right there, which made a loud click. Now they ring out naturally.

### New

- **Clear on Stop** (GLOBAL page, Tempo & Random). Turn it on if you would rather the tails fade out when you press stop. It fades to your dry signal, clears everything and fades back in, all within about 80 ms. Presets, Pour Me and A/B leave it as it is, and your project remembers it.

### Your projects

Every sound is unchanged: all 51 factory presets render sample for sample identically to 1.0.2. Projects made with earlier versions open with Clear on Stop off.

### Install

Download **Vessel-1.0.3-Windows-Setup.exe** below and run it. It installs the VST3, the CLAP and the standalone app, and replaces the earlier version in place. Then rescan plugins in your DAW.

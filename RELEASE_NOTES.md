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

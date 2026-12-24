# Vessel User Guide

**Resonant body effect by LowKei Audio.** Pour in any sound. It rings in your key.

**Pour any sound into a resonant body. It rings back in your key.**

Vessel is a resonant-body effect from LowKei Audio. Whatever you feed it (drums, vocals, pads, a full mix) excites a physical vessel made of glass, crystal, bronze, iron, wood, clay, a tube or a drum skin. The vessel sings back at its own pitches, which you can tune to a note or a whole chord so it always sits in the track. Pour water into it to bend its pitch, crack it, let the water slosh, send echoes back into it, and put it in a room. Two performance buttons, **SEAL** and **SHATTER**, are built for drops and transitions.

| | |
|---|---|
| Version | 1.0.3 |
| Formats | VST3, CLAP and standalone app |
| System | Windows, 64-bit |
| Factory presets | 51 |

## Install

1. Close your DAW and run **Vessel-1.0.3-Windows-Setup.exe**.
2. Choose the plugins with the standalone app, or the plugins only.
3. Open your DAW and rescan your plugins. Vessel is listed under **LowKei Audio**.

Windows may show a SmartScreen notice the first time. Choose **More info > Run anyway**.

| Item | Location |
|---|---|
| VST3 | `Vessel.vst3` in `C:\Program Files\Common Files\VST3` |
| CLAP | `Vessel.clap` in `C:\Program Files\Common Files\CLAP` |
| Standalone app (optional) | `C:\Program Files\LowKei\Vessel` |

To update, run the newer installer over the old version. To remove Vessel, open **Windows Settings > Apps > Installed apps**.

### Add Vessel to your DAW

| DAW | Steps |
|---|---|
| **FL Studio** | Options > **Manage plugins** > **Find installed plugins**. Then add Vessel to a mixer insert slot. VST3 and CLAP both work; use one format per project. |
| **Serato Studio** | Setup (cog icon) > **Plugins**. Turn on **Default VST Folder** and click **Scan**. Show the FX panel for a deck or track, then drag Vessel onto an FX slot. Serato Studio uses the VST3. |
| **Ableton Live** | Options > Preferences > **Plug-Ins**. Turn on **Use VST3 Plug-In System Folders** and click **Rescan**. |
| **Reaper, Bitwig Studio** | Rescan in the plugin settings. VST3 and CLAP both work. |


## Quick start

![Easy view](images/guide-easy.jpg)

1. Put Vessel on drums, a vocal or a pad. It opens in the **Easy** view.
2. Click a **Material**: Glass, Crystal, Bronze, Iron, Wood, Clay, Tube or Skin.
3. Set **Tuning** to **Chord**, then set the **Root** to the key of your track. The vessel now rings in key.
4. On drums, set **Excite** to **Hits** so only the hits ring.
5. Drag up and down on the vessel to pour water in or out. The pitch drops as it fills.

Good first presets: *Key Wash*, *Snare Ring* and *Minor Choir*.

## The two views

![Pro view](images/guide-pro.jpg)


Switch views with **EASY / PRO** at the top of the window. Switching never changes the sound.

## How it works

```
Input -> POUR -> [FRACTURE pre] -> BODY -> [FRACTURE post] -> LIQUID -> ECHO -> SPACE -> Output
                                    ^                                     |
                                    +----------- Echo Return -------------+
```

The **Body** is the heart: up to 16 resonant modes, like the partials of a struck glass or bell. The **Material** decides where those modes sit and how they ring. **Tuning** decides the pitch: a free frequency, a note, or a chord. The body follows the level of what you feed it, so turning up the ring time never makes it jump out of the mix.

## Easy view

| Control | What it does |
|---|---|
| **The vessel** | The animated display in the middle. **Drag up or down to pour water in or out** (Fill): the pitch drops like a filled glass and the highs soften. Scroll for fine steps, double-click to empty it. Rings radiate as the modes sing; the strip at the bottom shows every mode at its pitch. The water sloshes with Liquid, cracks spread with Fracture. |
| **Material** | Eight one-click tiles: **Glass** (wine glass), **Crystal** (singing bowl with slowly beating pairs), **Bronze** (church bell: hum, prime, minor-third tierce, quint, nominal), **Iron** (cast-iron plate, clangy), **Wood** (warm box, short), **Clay** (round, earthy jar), **Tube** (hollow pipe, odd harmonics), **Skin** (drum membrane, short and boomy). |
| **Tuning** | **Free**: any pitch in Hz (the Pitch knob). **Note**: tuned to Root and Octave. **Chord**: the modes are re-tuned to a chord stacked up the octaves (Octaves, Fifths, Major, Minor, Sus2, Sus4, Maj7, Min7, Dom7, Min9, Add9, Dim). Set the Root to your track's key and the vessel rings in key. |
| **Excite** | What rings the body. **Input**: everything. **Hits**: only transients (drums ping it, sustained sounds pass through). **Noise**: noise shaped by your sound, like a bowed rim (great on vocals and pads). |
| **Pitch / Decay / Body Mix / Spread** | Free pitch (Free tuning only), ring time, blend of the dry sound and the body, and how far apart the left and right sides are tuned (width and slow beating). |
| **SEAL** | Seals the vessel: whatever is ringing keeps ringing, nothing new gets in. Echo and Space keep running (turn **Seal Space Too** on in GLOBAL to freeze the room as well). |
| **SHATTER** | Ramps the vessel into pieces: cracks, grit and folding come in, the modes warp and drop, echoes get thrown. Let go and it reassembles quickly. **Shatter Time** and **Depth** are on the GLOBAL page. |
| **HOLD / LATCH** | Under each button. **HOLD**: only while pressed. **LATCH**: click on, click off. Right-click a button for the same choice. Both buttons are parameters, so you can automate them from your DAW for repeatable drops. |
| **Macros** | **Resonance** (body level, ring time, width), **Motion** (slosh, ripple, water speed), **Fracture** (cracks, grit, folding; drive and warp when Fracture is off), **Space** (echoes, room, width). Every preset assigns all four. The line under each macro shows how many targets it moves. |
| **Stages** | One-click power for Pour, Body, Fracture, Liquid, Echo and Space. |
| **Mix / Output** | Overall blend of dry and processed sound; final level. |
| **Dice** (top bar) | **Pour Me**: a random but musical vessel, always tuned, always safe. |

The bar along the bottom explains whatever is under your mouse. With the mouse over empty space, it shows what the current preset does.

## Pro view: every stage

Click **PRO** in the top bar. The vessel, SEAL, SHATTER and the macros stay on the right; the left side has four pages.

### VESSEL page

**Pour** conditions what goes into the vessel:

| Control | What it does |
|---|---|
| Drive | Warm saturation before the body, auto-levelled so it adds colour, not volume. |
| Strike | Transient shaper. Positive sharpens attacks so hits ring the body harder; negative softens them. |
| Tilt | Dark to bright, before the body. |
| Low Cut | Removes lows before the body so bass does not boom the low modes (20 Hz = off). |

**Body**:

| Control | What it does |
|---|---|
| Material / Tuning / Root / Octave / Chord / Excite | As in the Easy view. Root, Octave and Chord are active only in the tunings that use them. |
| Pitch | Fundamental in Free tuning (30 Hz to 2 kHz). |
| Fine | Fine tuning in cents, for tracks not tuned to A = 440 Hz. |
| Decay | How long the vessel rings (0.05 to 20 s; each material scales it). |
| Damping | How much faster the high modes die than the low ones. |
| Bright | Balance of low and high modes. |
| Warp | Squeezes (-) or stretches (+) the spacing of the modes: from hollow to clangorous. |
| Spread | Left and right tuned slightly apart: width and slow beating. |
| Modes | How many modes ring (4 to 16): fewer is purer, more is richer. |
| Glide | Pitch glide when the tuning changes (automate the Root for melodic glides). |
| Fill | Water level (the same as dragging the vessel). |
| Body Mix | Blend of the poured sound and the body. |

### FX page

**Fracture**: what happens when the vessel cracks.

| Control | What it does |
|---|---|
| Position | **Post**: cracks the ringing vessel. **Pre**: cracks the sound before it rings the vessel. |
| Crack | Glassy cracks triggered by the sound itself. Above 50%, pieces break away (short dropouts). Silent when the input is silent. |
| Grit | Bit and sample-rate reduction on one knob. |
| Fold | Wavefolding: glassy, then harsh. Quiet signals keep their level. |
| Shard | Ring modulation tuned to an inharmonic partner of the vessel's pitch: metallic shards that stay related to the tuning. |
| Tone / Mix | Dark to bright after the damage; blend of whole and fractured. |

**Liquid**: the water moving inside.

| Control | What it does |
|---|---|
| Sync / Rate | Speed of the water, free in Hz or locked to the host tempo. |
| Slosh | Every mode of the body wobbles in pitch on its own phase. |
| Ripple | A liquid chorus, its sweep shaped like a wave. |
| Turbulence | Smooth waves become random currents (bubbles in the display). |
| Mix | Blend of still and rippling sound. |

**Echo**: tape-flavoured echoes.

| Control | What it does |
|---|---|
| Sync / Time | Echo time, free (10 ms to 2 s) or a note value. |
| Feedback / Tone / Wobble | Repeats, darkening per repeat, tape wow. |
| Return | Sends the echoes **back into the vessel**, so every repeat rings it again. The return is automatically limited so echoes plus return can never run away. |
| Ping-Pong / Mix | Repeats bounce left and right; level of the echoes. |

**Space**: the room around the vessel. Mode (**Hall**, **Plate**, **Reverse** for sucked-in swells, **Gated**), Size, Decay (0.2 to 20 s), Pre-Delay, Damping, Low Cut, **Shimmer** (an octave-up halo rising out of the tail), Movement and Mix.

### MOD page

| Part | What it does |
|---|---|
| **LFO 1 / LFO 2** | Sine, Triangle, Saw Up, Saw Down, Square, S&H and Smooth Random. Free in Hz or synced. Random shapes are seeded per cycle, so a synced pattern repeats identically on every pass. |
| **Envelope** | Follows the input level: Attack, Release and Sensitivity. |
| **Drift** | Random movement, from stepped (0% Smooth) to gliding (100%). |
| **Matrix (16 slots)** | **Source** to **Destination** with a bipolar **Amount**. Sources: LFO 1, LFO 2, Envelope, Drift and the four macros. Destinations are grouped by stage; LFO and Drift rates are destinations too (modulate the modulators). **CLEAR ALL** empties the matrix, macros included. |

**Fastest way to modulate:** right-click any knob and choose **Modulate with** (LFO 1, LFO 2, Envelope, Drift) or **Assign to macro**. A thin outer ring on a knob shows its modulation range; a white dot shows where modulation and Shatter have actually moved it.

### GLOBAL page

| Section | Controls |
|---|---|
| **Levels & Output** | Input, Output, Mix, Width (0 to 200%), Bass Mono (keeps lows mono for club systems), **Delta** (hear only what Vessel adds) and the **Safety Limiter** (-0.3 dBFS ceiling, on by default). |
| **Performance** | Shatter **Ramp** time (20 ms to 8 s), Shatter **Depth**, and **Seal Space Too**. |
| **Tempo & Random** | Free Tempo (used when the host sends none, such as in the standalone app), Seed (same seed = same cracks, currents and random patterns every time) and **Clear on Stop**. With it off (the default), rings, echoes and tails keep sounding when your DAW stops, seeks or loops. With it on, they fade out smoothly when you stop. Presets, Pour Me and A/B leave this switch as it is, and your project remembers it. |

## Tips for DJs (Serato Studio)

- **Stay in key:** set Tuning to **Chord**, the **Root** to the track's key and the chord to its mode (Minor for minor keys). Try **Key Wash** and **Minor Choir**.
- **Drop trick:** load **Seal Drop**, set SEAL to **LATCH**, hit it on the last beat before the drop, and release on the one.
- **Build-ups:** **Shatter Riser** breaks the vessel apart over 8 seconds while you hold SHATTER; let go on the drop.
- **Drums in key:** **Snare Ring**, **Tuned Kick** and **Marimba Body** use Hits excitation so only the hits ring.

## Troubleshooting

| Problem | Fix |
|---|---|
| Vessel does not appear in the DAW | Make sure the whole `Vessel.vst3` *folder* is in `C:\Program Files\Common Files\VST3` (and `Vessel.clap` in `C:\Program Files\Common Files\CLAP`), then rescan as described above. |
| Windows SmartScreen warns about the installer | The installer is not yet code-signed. Click **More info**, then **Run anyway**. |
| The vessel sounds out of key | Set Tuning to **Note** or **Chord** and match the **Root** to the track's key. Use **Fine** for tracks not tuned to A = 440 Hz. Check that **Fill** is at 0% (water lowers the pitch). |
| Hardly any ring on a sound | Turn up **Body Mix** or **Decay**, or change **Excite**: Noise rings the body on almost anything; Hits only on attacks. |
| SEAL holds silence | Seal holds what is already ringing. Engage it while the vessel is singing, not after it has died away. |
| Synced effects don't follow the tempo in the standalone app | The app has no song tempo; set **Free Tempo** on the GLOBAL page. |
| The ring keeps sounding after I press stop | That is the default, so tails never cut off with a click. Turn on **Clear on Stop** on the GLOBAL page to have them fade out when you stop. |
| Interface too big or too small | Drag the bottom-right corner (70% to 200%). The size is saved with your project. |

**Support:** LowKei Audio, lkshot.com

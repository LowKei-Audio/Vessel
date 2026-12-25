# Vessel User Guide

**Resonant body effect by LowKei Audio.** Pour in any sound. It rings in your key.

**Pour any sound into a resonant body. It rings back in your key.**

Vessel is a resonant-body effect from LowKei Audio. Whatever you feed it (drums, vocals, pads, a full mix) excites a physical vessel made of glass, crystal, bronze, iron, wood, clay, a tube, a drum skin, steel or stone. The vessel sings back at its own pitches, which you can tune to a note or a whole chord so it always sits in the track. Pour water into it to bend its pitch, crack it, let the water slosh, send echoes back into it, and put it in a room. Two performance buttons, **SEAL** and **SHATTER**, are built for drops and transitions. New in 1.1, **MIDI Tune** lets you play the vessel from a keyboard, every note can **strike** it, and the **Key** (sidechain) input lets another track ring it.

| | |
|---|---|
| Version | 1.1.0 |
| Formats | VST3, CLAP and standalone app |
| System | Windows, 64-bit |
| Factory presets | 71 |
| Sidechain and MIDI input | Yes (optional) |

## Install

1. Close your DAW and run **Vessel-1.1.0-Windows-Setup.exe**.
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
2. Click a **Material**: Glass, Crystal, Bronze, Iron, Wood, Clay, Tube, Skin, Steel or Stone.
3. Set **Tuning** to **Chord**, then set the **Root** to the key of your track. The vessel now rings in key.
4. On drums, set **Excite** to **Hits** so only the hits ring.
5. Drag up and down on the vessel to pour water in or out. The pitch drops as it fills.
6. To play the vessel from a keyboard, set **MIDI Tune** to **Follow** and send MIDI to Vessel. Each note tunes it and strikes it.

Good first presets: *Key Wash*, *Snare Ring* and *Minor Choir*. New in 1.1: *Handpan Drift*, *Play the Handpan* and *Kick Rings Bell*.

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

New in 1.1, two more things can ring the Body. The **Key** (sidechain) input can ring it instead of, or with, your track (**Ring From**), and each **MIDI note** can strike it. MIDI notes can also tune it (**MIDI Tune**).

## Easy view

| Control | What it does |
|---|---|
| **The vessel** | The animated display in the middle. **Drag up or down to pour water in or out** (Fill): the pitch drops like a filled glass and the highs soften. Scroll for fine steps, double-click to empty it. Rings radiate as the modes sing; the strip at the bottom shows every mode at its pitch. The water sloshes with Liquid, cracks spread with Fracture. |
| **Material** | Ten one-click tiles: **Glass** (wine glass), **Crystal** (singing bowl with slowly beating pairs), **Bronze** (church bell: hum, prime, minor-third tierce, quint, nominal), **Iron** (cast-iron plate, clangy), **Wood** (warm box, short), **Clay** (round, earthy jar), **Tube** (hollow pipe, odd harmonics), **Skin** (drum membrane, short and boomy), **Steel** (a handpan or steel pan: a tuned fundamental, octave and twelfth that beat slowly), **Stone** (a struck stone slab: dry, hard and woody). |
| **Tuning** | **Free**: any pitch in Hz (the Pitch knob). **Note**: tuned to Root and Octave. **Chord**: the modes are re-tuned to a chord stacked up the octaves (Octaves, Fifths, Major, Minor, Sus2, Sus4, Maj7, Min7, Dom7, Min9, Add9, Dim). Set the Root to your track's key and the vessel rings in key. |
| **Excite** | What rings the body. **Input**: everything. **Hits**: only transients (drums ping it, sustained sounds pass through). **Noise**: noise shaped by your sound, like a bowed rim (great on vocals and pads). |
| **MIDI Tune** | **Off**: MIDI notes only strike the vessel. **Follow**: the last note you play sets its pitch. **Chord**: the notes you hold together become its modes. More on the PLAY page. |
| **Ring From** | What rings the vessel: this track (**Input**), the sidechain (**Key**) or **Both**. You always hear this track through it. It is dimmed until a sidechain is connected. |
| **Pitch / Decay / Body Mix / Spread** | Free pitch (Free tuning only), ring time, blend of the dry sound and the body, and how far apart the left and right sides are tuned (width and slow beating). |
| **SEAL** | Seals the vessel: whatever is ringing keeps ringing, nothing new gets in. Echo and Space keep running (turn **Seal Space Too** on in GLOBAL to freeze the room as well). |
| **SHATTER** | Ramps the vessel into pieces: cracks, grit and folding come in, the modes warp and drop, echoes get thrown. Let go and it reassembles quickly. **Shatter Time** and **Depth** are on the GLOBAL page. |
| **HOLD / LATCH** | Under each button. **HOLD**: only while pressed. **LATCH**: click on, click off. Right-click a button for the same choice. Both buttons are parameters, so you can automate them from your DAW for repeatable drops. |
| **Macros** | **Resonance** (body level, ring time, width), **Motion** (slosh, ripple, water speed), **Fracture** (cracks, grit, folding; drive and warp when Fracture is off), **Space** (echoes, room, width). Every preset assigns all four. The line under each macro shows how many targets it moves. |
| **Stages** | One-click power for Pour, Body, Fracture, Liquid, Echo and Space. |
| **Mix / Output** | Overall blend of dry and processed sound; final level. |
| **Dice** (top bar) | **Pour Me**: a random but musical vessel, always tuned, always safe. |

The bar along the bottom explains whatever is under your mouse. With the mouse over empty space, it shows what the current preset does.

The bar at the top has the **preset browser** (click the name), arrows to step through presets, **SAVE**, **A/B** with **Morph**, and the dice.

**Preset browser:** type to search names, categories and descriptions. Click a preset to hear it, double-click to load it and close. Click a star to add a favorite. The up and down arrow keys step through the results. Right-click the preset name for a quick menu with **Copy A to B**.

**A/B Morph:** click **B** (it starts as a copy of A), change the sound, then drag **Morph** to glide every knob between the two. Automate Morph for transitions. Switches and lists, such as Material and Tuning, stay as they are in the slot you clicked last.

## Pro view: every stage

Click **PRO** in the top bar. The vessel, SEAL, SHATTER and the macros stay on the right; the left side has five pages.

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

### PLAY page

**MIDI Tune**

| Control | What it does |
|---|---|
| **MIDI Tune** | **Off**, **Follow** or **Chord** (see the Easy view). The vessel follows its knobs until you play. Then your notes tune it, and they hold after you let go, so it stays in tune between phrases. A new chord starts with the first note you play while nothing is held. With a **Chord** tuning, Follow moves the chord's root. |
| **Note Strike** | How hard each MIDI note strikes the vessel, with its velocity. 0% = notes only retune it. A strike rings the vessel even when the track is silent, so you can play Vessel like an instrument. |
| **Glide** | The same knob as on the VESSEL page: how the pitch travels from note to note. 0 ms jumps. |
| **STRIKE** | Strikes the vessel at its current tuning. Click it, automate **Strike Pad**, or play it from MIDI. |
| **The readout** | The note or chord the vessel is tuned to right now. |

**Key Input**

| Control | What it does |
|---|---|
| **Ring From** | **Input**, **Key** or **Both** (see the Easy view). With no sidechain connected, the vessel rings from this track. |
| **Key Gain** | Level of the sidechain as it rings the vessel, -24 to +24 dB. |
| **The meter** | How loud the sidechain is arriving, with a line that says whether one is connected. |

**MIDI Pads & Learn**

| Control | What it does |
|---|---|
| **Seal, Shatter, Strike** | The note that plays each pad (C1, C#1 and D1 by default, notes 36 to 38). Every other note plays MIDI Tune. |
| **PADS ON, HOLD / TOGGLE, channel** | Switch the pads on or off, choose whether a note holds or toggles Seal and Shatter, and pick the MIDI channel Vessel listens to (for MIDI Tune too). |
| **MIDI Learn** | Right-click any knob or performance button, choose **MIDI Learn**, then move a hardware control. **FORGET CCS** clears every learned control. The map and the pads' notes are saved with your project, never in a preset. |

### Connect a sidechain (Key input)

| DAW | Steps |
|---|---|
| **FL Studio** | In the Mixer, select Vessel's track, right-click the arrow under the source track and choose **Sidechain to this track**. Then open Vessel's plug-in options (cog) > **Processing** and set the sidechain input to that track. |
| **Serato Studio** (2.1.2 or later) | On Vessel's FX slot, choose the deck, pad or track from the **Sidechain input** list. |
| **Ableton Live** | Open the device's sidechain section (the triangle in the title bar) and choose the source track. |

Then set **Ring From** to **Key** or **Both**. The sidechain itself is never passed through: you hear only the vessel it rings. It also drives the **Key Input** modulation source.

### Send MIDI to Vessel

| DAW | Steps |
|---|---|
| **FL Studio** | Open Vessel's plug-in options (cog) and set a MIDI **Input port**. Add a **MIDI Out** channel with the same port number. Its notes play MIDI Tune and the pads, and its controllers work with MIDI Learn. |
| **Ableton Live** | On a MIDI track, set **MIDI To** to Vessel's track, then choose **Vessel** in the list below it. |
| **Serato Studio** | Serato Studio does not send MIDI to effects. Use the on-screen buttons, or automate **Seal**, **Shatter** and **Strike Pad**. |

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
| **Envelope** | Follows the level of what rings the vessel (this track, or the sidechain with **Ring From**): Attack, Release and Sensitivity. |
| **Drift** | Random movement, from stepped (0% Smooth) to gliding (100%). |
| **Matrix (16 slots)** | **Source** to **Destination** with a bipolar **Amount**. Sources: LFO 1, LFO 2, Envelope, Drift, the four macros and (1.1) **Key Input**, the level of the sidechain. Destinations are grouped by stage; LFO and Drift rates are destinations too (modulate the modulators). **CLEAR ALL** empties the matrix, macros included. |

**Fastest way to modulate:** right-click any knob and choose **Modulate with** (LFO 1, LFO 2, Envelope, Drift, Key Input) or **Assign to macro**. A thin outer ring on a knob shows its modulation range; a white dot shows where modulation and Shatter have actually moved it.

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
- **A kick that rings in key:** put **Kick Rings Bell** on a pad or vocal track and choose your kick deck or track in the **Sidechain input** list. Every kick rings a tuned bell on that track.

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
| MIDI notes do nothing | Check that your DAW sends MIDI to Vessel (see **Send MIDI to Vessel**), that the channel on the PLAY page matches, and that **MIDI Tune** is on. Notes 36 to 38 play the pads, not MIDI Tune. |
| The vessel ignores its Root and Octave | **MIDI Tune** holds the last notes you played. Set it to **Off** to go back to the knobs. |
| The sidechain does not ring the vessel | Set **Ring From** to **Key** or **Both**, and check the meter on the PLAY page. With no sidechain connected, the vessel rings from its own track. |
| Vessel shows no sidechain or MIDI input after updating | Rescan your plugins once: 1.1 added a sidechain and a MIDI input. |
| Interface too big or too small | Drag the bottom-right corner (70% to 200%). The size is saved with your project. |

**Support:** LowKei Audio, lkshot.com

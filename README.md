# Juicez for MPC

![Juicez](docs/screenshots/juicez.png)

Juicez is a six-voice polysynth for Akai MPC standalones, in the style of the Roland JX-3P from 1983.

* Two DCOs per voice. DCO-1 plays saw, pulse or square at 16', 8' or 4'. DCO-2 adds noise, a tune of ±12 semitones,
  a fine tune, and cross mod: sync or metal.
* A resonant 24 dB low-pass filter with a four-step high-pass in front, envelope and LFO depth, and pitch follow.
* One ADSR for both the filter and the amp, or a plain gate for the amp, and a second ADSR for the amp or the PWM.
* Everything the JX-3P's programmer reaches, including the LFO and ENV switches for each DCO, plus the extras of the
  later programmer upgrades: pulse width for each DCO, PWM, key assign modes, velocity routing, key-synced LFO, two
  assignable modulation routes (mod wheel, aftertouch, velocity, expression, breath), chord memory and a patch
  generator.
* A patch library: the factory programs, then JX-3P patches you load from SysEx banks or from tape-dump recordings.
* An LFO with sine, square and random waves and a delayed fade-in.
* The stereo chorus, on or off.
* A 128-step polyphonic step sequencer with rests and ties, sixteen step buttons and a step editor. The pattern
  saves with your MPC project.
* Beyond the original: unison and solo modes, glide, an arpeggiator, velocity, a little analogue drift, and the mod
  wheel for vibrato.
* 150 original programs.

Not affiliated with or endorsed by Roland or Retroaktiv. JX-3P is a trademark of Roland Corporation, used here only to
say what Juicez is modelled on. No sounds, samples or artwork from the original are included.

## Requirements

* MPC OS 3.10.1 or later.
* On the MPC, go to **Preferences > Enhancements (Beta)**. Turn on **Enable Enhancements** and
  **External Plugin Support**.
* Juicez is an instrument, so it does not run on the MPC Sample.

## Install

1. Download `juicez-<version>-mpc.zip` and unzip it.
2. Copy the folder `GreasyCratez - VST - Juicez` into a folder named `VST2 Plugins` at the root of an MPC drive.
3. Restart the MPC.
4. On a plugin track, pick **External VST Plugins > GreasyCratez > Juicez**.

The same folder works on 32-bit and 64-bit MPCs. To remove Juicez, delete the folder.

## Pages and Q-Links

Each Q-Link bank is one column of four controls, and each column is one section of the panel. Read each column from
top to bottom. The top Q-Link knob turns the top control. Touch a control to select its bank.

**FILTER**

| Bank 1: VCF | Bank 2: VCF MOD | Bank 3: ENVELOPE | Bank 4: VCA + CHORUS |
|---|---|---|---|
| Cutoff | VCF Env | Attack | VCA Level |
| Resonance | VCF Env Pol | Decay | VCA Mode |
| HPF | VCF LFO | Sustain | Chorus |
| Pitch Follow | Velocity | Release | Volume |

**DCO**

| Bank 1: DCO-1 | Bank 2: DCO-2 | Bank 3: DCO MOD | Bank 4: LFO |
|---|---|---|---|
| Source Mix | DCO2 Tune | DCO LFO | LFO Rate |
| DCO1 Range | DCO2 Fine | DCO Env | LFO Delay |
| DCO1 Wave | DCO2 Range | DCO Env Pol | LFO Wave |
| Cross Mod | DCO2 Wave | DCO Mod To | Mod Wheel |

**PLAY**

| Bank 1: VOICE | Bank 2: KEYS | Bank 3: ARP | Bank 4: SEQUENCER |
|---|---|---|---|
| Voice Mode | Transpose | Arp | Sequencer |
| Glide | Bend Range | Arp Rate | Seq Rate |
| Uni Detune | Hold | Arp Octaves | Seq Rest |
| Drift | | Arp Gate | Seq Tie |

**MOD** (new in 0.3.0, the programmer's third page)

| Bank 1: DCO-1 MOD | Bank 2: DCO-2 MOD | Bank 3: ENVELOPE 2 | Bank 4: VCA / KEYS |
|---|---|---|---|
| DCO1 LFO | DCO2 LFO | ENV2 Attack | VCA Env |
| DCO1 ENV | DCO2 ENV | ENV2 Decay | LFO Sync |
| DCO1 PW | DCO2 PW | ENV2 Sustain | Vel Dest |
| PWM Depth | PWM Source | ENV2 Release | Key Assign |

**SEQ** (new in 0.3.0: the sequencer's steps and their editor)

| Bank 1: SEQUENCER | Bank 2: STEP | Bank 3: PITCH | Bank 4: EDIT |
|---|---|---|---|
| Sequencer | Seq Step | Step Up (+1) | Step Insert |
| Seq Rate | Seq Edit | Step Down (-1) | Step Delete |
| Seq Gate | Step Rest | Step Oct Up (+12) | |
| | Step Tie | Step Oct Down (-12) | |

**PATCH** (new in 0.3.0: the patch library, generator and assigns)

| Bank 1: PATCH | Bank 2: GENERATOR | Bank 3: ASSIGN 1 | Bank 4: ASSIGN 2 |
|---|---|---|---|
| Patch | Gen Type | Assign1 Src | Assign2 Src |
| Patch Prev | Generate | Assign1 Dst | Assign2 Dst |
| Patch Next | Chord | Assign1 Amt | Assign2 Amt |

<p>
<img src="docs/skin-preview/Juicez - FILTER (clean).png" width="32%" alt="FILTER">
<img src="docs/skin-preview/Juicez - DCO (clean).png" width="32%" alt="DCO">
<img src="docs/skin-preview/Juicez - PLAY (clean).png" width="32%" alt="PLAY">
<img src="docs/skin-preview/Juicez - MOD (clean).png" width="32%" alt="MOD">
<img src="docs/skin-preview/Juicez - SEQ (clean).png" width="32%" alt="SEQ">
<img src="docs/skin-preview/Juicez - PATCH (clean).png" width="32%" alt="PATCH">
</p>

FILTER and DCO are the programmer: a black steel box with a red band top and bottom, sitting on the synth behind the
keys. Small knobs carry a 0 to 10 scale, the large knobs are selectors with their choices printed round them, and
the slide switches move up and down. PLAY is the synth's own front panel, with a row of lamp buttons under coloured
strips for every choice, below a picture of the whole instrument. MOD is a third programmer page. SEQ and PATCH are
that front panel seen whole, with the original's line of sixteen lamp buttons over the keys. The value of each control is shown beside it in red.
Double-tap a knob for the large value overlay.

### A few controls

* **Source Mix** blends DCO-1 (left) and DCO-2 (right).
* **Cross Mod: Sync** restarts DCO-2 with every cycle of DCO-1. Tune DCO-2 up, or sweep it with **DCO Env** and
  **DCO Mod To: DCO2**, for the sync scream. **Metal** lets DCO-2 modulate DCO-1, as on the original: DCO-1 keeps its pitch and gains ring-type
  sum and difference tones, for bells and clangs. Turn Source Mix towards DCO-1 to hear more of it.
* **DCO Env Pol** and **VCF Env Pol** turn the envelope's direction over.
* **VCA Mode: Gate** opens the amp at full level for as long as a key is down. The envelope still drives the filter.
* **Bend Range**: Narrow, Mid and Wide bend a whole step, a major third and a fifth.
* **Hold** keeps notes sounding after you let go. A sustain pedal (CC 64) does the same.
* **Voice Mode**: Poly plays six notes. Unison stacks all six voices on one note, spread by **Uni Detune**. Solo plays
  one voice, legato. **Glide** works in every mode.
* **Drift** gives each voice its own small offset in pitch, filter and envelope time, like six analogue voice cards.
  Turn it to 0 for a clean digital sound.

### The MOD page

* **DCO1 LFO / ENV** and **DCO2 LFO / ENV** switch the pitch modulation on or off for each DCO, as on the JX-3P's
  programmer. **DCO Mod To: DCO-2** (DCO page) still keeps DCO-1 steady whatever its switches say.
* **DCO1 PW** and **DCO2 PW** set the pulse wave's width, from 50 % (hollow) to 5 % (thin). The square wave stays at
  50 %. **PWM Depth** sweeps the width of the pulse and square waves, from the LFO, envelope 1 or envelope 2
  (**PWM Source**).
* **ENVELOPE 2** is a second ADSR. **VCA Env: ENV-2** gives the amp its own envelope, so the filter and the amp can
  move apart (a plucked filter over a slow swell, for example).
* **LFO Sync: Key** restarts each voice's LFO with its note. **Free** runs one LFO for all voices, as on the original.
* **Vel Dest** sends velocity to the filter and the amp (Both), or to one of them. **Velocity** (FILTER page) sets
  how much.
* **Key Assign**: **Poly 1** gives a repeated note its old voice back, as the JX-3P does. **Rotary** moves to the next
  voice every time, so releases ring over each other. **Poly 2** always takes the lowest free voice.

### The PATCH page

* **Patch** picks a patch: the 150 factory programs first (places 1-160), then every JX-3P patch found in the
  plugin's `Content/Patches` folder. The sixteen buttons pick a patch directly, and
  keys **A** to **H** choose the group of sixteen (A to H: factory programs 1-128; the knob reaches 129-150 and the
  imported patches, which start at place 161). **PREV** and **NEXT** step to the next patch that is not empty. The slot shows the full name,
  and where it came from. A factory patch sets the volume as its program does; a JX-3P patch or
  a generated one leaves the volume alone.
* **Generate** makes a new random patch of the **Gen Type** (Any, Bass, Poly, Pad, Strings, Brass, Bells, Keys,
  Sync FX) inside ranges that keep it playable. **Init** gives a plain starting sound. The generated patch is not
  stored: save it as an MPC preset if you like it.
* **Chord** (chord memory): hold a chord of two or more keys and touch **CHORD**. From then on each key plays that
  chord shape from itself. Touched with no chord held, it plays the last chord learned (C major at first). The
  chord is shown beside the button. Touch CHORD again to turn it off. The chord saves with the MPC project.
* **Assign 1 and 2** route a controller to a destination: **Src** is the mod wheel, aftertouch, velocity,
  expression (CC 11) or breath (CC 2); **Dst** is cutoff, resonance, VCF env depth, VCF LFO depth, vibrato, DCO-2
  pitch, the source mix, PWM, VCA level or LFO rate; **Amt** sets the amount, either way.

### Loading JX-3P patches

Copy patch files into `Content/Banks` (or `Content/Patches`; an update replaces both, so keep a copy) inside the `GreasyCratez - VST - Juicez` folder on your MPC drive, then load
Juicez again. It reads:

* **.syx** SysEx banks from JX-3P MIDI retrofit firmware (the 32-patch bank dump, 1351 bytes) and similar
  nibble-packed banks, including 64-patch MKS-30-size banks;
* **.bin** raw patch data (26-byte tape records or 21-byte tone records);
* **.wav** a recording of the JX-3P's tape SAVE, the cassette dump. Record it clean and trim it to the dump.

The patches appear after the factory places, named by their place on the instrument (A-1 to D-16) and the file.
A JX-3P patch sets every JX-3P setting from the file, and Juicez's own extras (pulse width, PWM, envelope 2, voice
mode, glide, drift, velocity) to plain settings, so it sounds as the patch did on the instrument. Up to 448 patches
are read, once, when Juicez loads. Sequence dumps and other programmers' own formats are not read. See
`Content/Patches/README.txt`.

### Arpeggiator

Hold a chord with **Arp** set to Up, Down, Up+Dn, Random or Played. **Arp Rate** runs from 1/4 to 1/32, including
triplets and a dotted eighth, and follows the MPC's tempo. When the MPC is playing, the arpeggiator locks to its
bar grid. **Arp Octaves** spreads the chord over one to four octaves, and **Arp Gate** sets the note length.
Hold works with the arpeggiator.

### Step sequencer

1. Set **Sequencer** to **Write**. This starts an empty pattern.
2. Play one note or chord for each step. Notes struck together count as one chord.
3. Tap **Seq Rest** to add a rest, and **Seq Tie** to hold the step before it for one more step. Each tap adds one
   step, whether the switch shows On or Off.
4. Set **Sequencer** to **Play**. Hold a key: the pattern plays from that key. Middle C plays it as written, and other
   keys transpose it. **Seq Rate** sets the step length.

A pattern holds up to 128 steps and six notes a step. It saves with the MPC project, not with the preset.

### The step editor (SEQ page)

The sixteen buttons over the keys are sixteen steps, as on the original's panel. The slot above them shows each step:
its lowest note and how many more it has (`C4+2` is C4 and two others; C4 is middle C), `-` for a rest, `~` for a tie
and a dot where the pattern has ended. A bar runs under the step playing now. Keys **1** to **8** on the left jump
sixteen steps at a time, and the coloured row that lights up shows which steps you see. The left end of the slot
spells out every note of the step you picked.

1. Touch a step button, or turn **Step**, to pick a step.
2. Touch **EDIT**. Now a note or chord you play replaces the step you picked, and Juicez moves on to the next one. You
   hear the notes as you play them. A step picked past the end fills the gap with rests, up to sixteen of them; picked
   further out than that, the note lands at the end of the pattern.
3. **+1 / -1** move every note of the step by a semitone, **+12 / -12** by an octave. **REST** and **TIE** turn
   the step into a rest or a tie. **INS** puts a copy of the step in front of it, **DEL** removes it.
4. **Gate** sets how long each step's notes sound, from a staccato blip to legato.

Editing works while the pattern plays. Touch EDIT again to play the synth normally.

## Factory programs

150 programs: sixteen per PATCH group key A to H (1-128), and 129-150 on the Patch knob. They recreate the character of the classic early-80s two-DCO
polysynth sounds, programmed by ear for Juicez (no factory data copied, no maker names), and use what Juicez adds:
PWM, the second envelope, per-DCO pitch switches, key assign, the ASSIGN routes, chord memory, and the output stage
(Brilliance, Circuit Mod, Condition).

* **A, brass and strings:** Init, the 2-saw pop brass, swell and fanfare brass, the detuned-saw stab, a solo trumpet
  (aftertouch adds vibrato), PWM string ensembles, the slow resonant sweep, a rotary-assigned space harp.
* **B, pads and textures:** brass-and-strings, orchestra, lone PWM line, ethereal and drifting pads, a noise riser, a
  glass choir, a key-synced rotary PWM pad, a pad whose filter opens after the sound (ENV-1 filter, ENV-2 amp), tape
  and chord-memory vapor pads, a cinematic horn pad (aftertouch opens it and bends it).
* **C, bass:** eighties square + sub, funk and Detroit basses, acid squelch (filter on ENV-1, amp held by ENV-2),
  tech house and retrowave basses, a PWM Reese, a long 808-style glide, sync and metal growls, unison, key-synced
  wobble, slap, and an arpeggiated octave bass.
* **D, leads, sync and metal:** the sync sweep the original is known for, sync wah, sync lead, a lead whose mod wheel
  sweeps the synced DCO-2, retrowave, PWM and unison leads, whistle, flute and theremin, an aftertouch lead, metal
  lead, and four bells (cross-mod and tuned).
* **E, keys, plucks, arps, chords, effects:** clav, funk, combo organ, electric piano, plucks, a square-wave arp,
  a Minneapolis stab, an Italo arp, harpsichord, marimba, house and dub chords (chord memory), laser zap, random
  bubbles, wind and surf, lo-fi keys.

* **F, more eighties poly:** warm brass pad, horn section, power-chord stab, low and octave strings, synth choir,
  PWM brass, glass keys, poly sync keys, funky wah keys, unison brass lead, orchestra hit, tape flutes, neon poly.
* **G, hip-hop, R&B, soul, funk:** boom bap keys, a funk whine lead, a mouth lead (mod wheel opens it), funk bass,
  soul strings, neo-soul pad, velvet electric piano, trap bells and pad, a drill slide sub, lo-fi pluck, dusty choir,
  chopped organ, wobble keys (Circuit Mod), smooth sub glide.
* **H, house, techno, trance, electro, italo:** deep house chord, organ house bass, a second acid line, a Detroit
  fifth stab, techno rumble, electro / random / synthpop / sync-sweep arps, trance pluck, hands-up unison lead,
  Italo lead, rave organ stab, minimal click, Euro bass, a filter house pad (mod wheel = cutoff).
* **I, cinematic, ambient, effects:** a noir brass pad (aftertouch opens and bends it), ice cavern, dark matter
  drone, shimmer bells, distant thunder, siren, UFO landing, sub pulse drone, arctic wind, glass harmonics, slow
  motion strings, haunted music box, tape warble pad, radar ping, computer bleeps, starlight arp.
* **145-150 (Patch knob), game sounds:** chip square lead, chip pulse arp, chip noise hit, chip bass, arcade laser,
  power-up arpeggio.

Every program is level-matched by `tools/factory_bank.py --level` (loudest 400 ms of a test phrase at -17 dBFS,
peaks under -3 dBFS; short plucks and single-voice basses sit a little lower, held by their peaks). The bank lives in
`tools/factory_bank.py`, which writes `src/juicez_presets.h`. Recipes were checked against the published factory
patch lists of those instruments (synthmania.com) and Roland's own sound-design articles on Juno basses and
Jupiter-8 poly presets; only descriptions and general settings were used.

## How it compares with the original

Juicez is a recreation by ear and by the published specifications. It is not a circuit simulation. It has not yet been
compared side by side with a JX-3P.

* **The same:** six voices, two DCOs a voice with the same ranges, waves, sync and metal cross mod, noise on DCO-2,
  the source mix, a four-step high-pass, a 24 dB resonant low-pass with envelope, LFO and pitch follow, one ADSR, the
  gate mode, an LFO with sine, square and random and a delay, chorus on or off, three bend ranges, hold, transpose,
  and a 128-step polyphonic sequencer with rests and ties.
* **Modelled, not measured:** the filter's character, the chorus's timing, the envelope curves and the oscillator
  levels. They follow the published behaviour of this kind of circuit.
* **The programmer:** every control of the JX-3P's own programmer is on the FILTER, DCO and MOD pages, including the
  LFO and ENV switch of each DCO.
* **Like the later programmer upgrades:** pulse width and PWM, a second envelope, velocity routing, key assign modes, a
  key-synced LFO, two assignable controller routes, chord memory, a patch generator with categories and an init
  patch, a step editor for the sequencer, and a librarian that reads SysEx banks. Not included: chaining several
  units, sending SysEx or MIDI (an MPC plugin cannot send MIDI), and writing patches back to files. Save your sounds
  as MPC presets instead.
* **Added:** unison, solo, glide, drift, the mod wheel vibrato, the arpeggiator (the original has none), and
  tempo sync for the sequencer.
* **Tape:** Juicez reads the original's tape dumps (as WAV recordings) but does not write them. Its factory sounds are
  not copied. The 150 programs are new.
* **Patch files:** the SysEx bank layout was worked out from published descriptions and checked against files made to
  that description, not against dumps from a real instrument. The tape reader has been tested only on synthesized
  tape recordings so far. If one of your files does not load, please open an issue and attach it.

## Tested on

From [tested.json](tested.json): 0.6.0 was tested on the MPC Key 61 (MPC OS 3.11.0.12) on 2026-12-17. 0.6.1 only adds the Sounds mode tile and Track Edit icon to 0.6.0 and has not been on an MPC itself. Every build passes the SDK's validator and its MPC host
simulator, and the tests in this repo.

## Build from source

Put this folder in the `plugins/` folder of Akai's MPC Plugin SDK. With Python and Pillow installed, run
`python tools/build_all.py`. The output is `build/GreasyCratez - VST - Juicez`, and the zip is in `dist/`.

The pages are 3D pictures baked once with Blender and checked in (`tools/chassis/`). The build does not need Blender.
To change the artwork: edit `tools/panel_geom.py` (positions) or `tools/panel_paint.py` (the print), run
`python tools/panel_paint.py`, then `blender -b -P tools/render_plates.py -- --page FILTER` (and `DCO`, `MOD`, `PLAY`,
`SEQ`, `PATCH`, `HERO`).

`python tools/build_all.py test` runs only the sound engine tests. On Linux or WSL, `tools/check_linux.sh` also runs
them under AddressSanitizer and runs the end-to-end test of the built plugin, which checks among other things that
the MPC's knobs follow a preset picked from its PRESET menu.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, see [LICENSE](LICENSE). All DSP is original. The skin's 3D models, print and lettering are original and made
from code. Its fonts, Barlow Semi Condensed and Archivo Black, use the SIL Open Font License
([tools/fonts/OFL.txt](tools/fonts/OFL.txt), [tools/fonts/OFL-ArchivoBlack.txt](tools/fonts/OFL-ArchivoBlack.txt)).
Built with Akai's MPC Plugin SDK.

## Changes

* **0.6.2** Patch files can also go in `Content/Banks` in the plugin folder. Tested on the MPC Key 61 (MPC OS 3.11.0.12).

* **0.6.1** Sounds mode tile and Track Edit icon added. Sound, parameters and Q-Links unchanged.

* **0.6.0** 70 more programs (150): eighties poly, hip-hop / R&B / soul, house / techno / trance, cinematic and
  ambient effects, and game sounds. The PATCH page's keys A to H now all hold factory programs (1-128); 129-150
  and imported JX-3P banks (from place 161) are on the Patch knob and PREV / NEXT. First public release; tested on the MPC Key 61 (MPC OS 3.11.0.12) on 2026-12-17.
* **0.5.0** New factory bank: all 80 programs rewritten (A to E full), modelled on the classic two-DCO
  polysynth sounds and using the 0.3.0 programmer extras and the 0.4.0 output stage. Programs are now in groups of
  sixteen by kind (see Factory programs). Earlier program numbers point at different sounds: patches saved in MPC
  projects keep their own settings. Not yet heard on an MPC.
* **0.4.0** Output stage: Brilliance (the front panel's tone control), Circuit Mod (slow per-voice wander) and
  Condition (an aged unit's dull, driven, hissy output); PLAY's sequencer column became TONE.
* **0.3.1** Engine check against the JX-3P. Sound changes: **Metal** now works as the owner's manual describes it,
  DCO-2 modulating DCO-1 with DCO-1's own pitch kept (0.3.0 ring-modulated DCO-2 by DCO-1 instead); the three metal
  presets were rebalanced and level-matched to stay close to how they were. **Sync** with a pulse wave on DCO-2 lost a
  one-sample spike on every DCO-1 cycle (a faint buzz). The DCOs now run free like the original's, so each note starts
  at its own point in the wave instead of every note having the same attack. Output is mono up to the chorus, as on
  the JX-3P: with the chorus off left and right are identical; with it on the two sides swirl in opposite directions and
  average out centred (all 77 programs within 0.4 dB). Not yet heard on an MPC.
* **0.3.0** Everything the JX-3P's programmer reaches, and the extras of the later programmer upgrades. Three new
  pages: MOD (per-DCO LFO and ENV switches, pulse width, PWM, envelope 2, VCA envelope, LFO key sync, velocity
  routing, key assign), SEQ (sixteen step buttons with their notes, and a step editor) and PATCH (a patch library on
  the same sixteen buttons, a patch generator, chord memory, two assignable controller routes). Loads JX-3P patches from SysEx
  banks, raw patch files and tape-dump WAVs. Aftertouch, expression and breath now reach Juicez. Five new presets, plus
  a modern bank of 50 more (77 programs): lo-fi keys, synthwave, house and garage, R&B, trap and drill, city pop,
  ambient, techno and pop, all original and level-matched to the first 27.
  Sound change: the pulse wave was off-centre (a DC offset) and is now centred, so patches with the pulse wave can
  sound a little different. The first three pages, their Q-Link banks and all saved projects are unchanged.
  Not yet seen or heard on an MPC.
* **0.2.0** New look, modelled on the JX-3P and its programmer: the programmer box on the synth (FILTER, DCO) and the
  synth's front panel (PLAY), as 3D renders with live pointers, slide switches and lamp buttons. The arpeggiator and
  sequencer choices are now buttons; they were lists that showed no text on the MPC. Q-Link banks did not change, and
  neither did the sound, the parameters or the presets. Not yet seen on an MPC.
* **0.1.0** First test build.

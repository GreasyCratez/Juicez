# Juicez for MPC

Juicez is a six-voice polysynth for Akai MPC standalones, in the style of the Roland JX-3P from 1983.

* Two DCOs per voice. DCO-1 plays saw, pulse or square at 16', 8' or 4'. DCO-2 adds noise, a tune of ±12 semitones,
  a fine tune, and cross mod: sync or metal.
* A resonant 24 dB low-pass filter with a four-step high-pass in front, envelope and LFO depth, and pitch follow.
* One ADSR for both the filter and the amp, or a plain gate for the amp.
* An LFO with sine, square and random waves and a delayed fade-in.
* The stereo chorus, on or off.
* A 128-step polyphonic step sequencer with rests and ties. The pattern saves with your MPC project.
* Beyond the original: unison and solo modes, glide, an arpeggiator, velocity, a little analogue drift, and the mod
  wheel for vibrato.
* 22 original presets.

Not affiliated with or endorsed by Roland. JX-3P is a trademark of Roland Corporation, used here only to say what
Juicez is modelled on. No sounds, samples or artwork from the original are included.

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

<p>
<img src="docs/skin-preview/filter.png" width="32%" alt="FILTER">
<img src="docs/skin-preview/dco.png" width="32%" alt="DCO">
<img src="docs/skin-preview/play.png" width="32%" alt="PLAY">
</p>

The previews show the layout. On the MPC the knobs and switches are the SDK's film-strip controls in Juicez orange.

### A few controls

* **Source Mix** blends DCO-1 (left) and DCO-2 (right).
* **Cross Mod: Sync** restarts DCO-2 with every cycle of DCO-1. Tune DCO-2 up, or sweep it with **DCO Env** and
  **DCO Mod To: DCO2**, for the sync scream. **Metal** multiplies the two DCOs for bells and clangs.
* **DCO Env Pol** and **VCF Env Pol** turn the envelope's direction over.
* **VCA Mode: Gate** opens the amp at full level for as long as a key is down. The envelope still drives the filter.
* **Bend Range**: Narrow, Mid and Wide bend a whole step, a major third and a fifth.
* **Hold** keeps notes sounding after you let go. A sustain pedal (CC 64) does the same.
* **Voice Mode**: Poly plays six notes. Unison stacks all six voices on one note, spread by **Uni Detune**. Solo plays
  one voice, legato. **Glide** works in every mode.
* **Drift** gives each voice its own small offset in pitch, filter and envelope time, like six analogue voice cards.
  Turn it to 0 for a clean digital sound.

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

## How it compares with the original

Juicez is a recreation by ear and by the published specifications. It is not a circuit simulation. It has not yet been
compared side by side with a JX-3P.

* **The same:** six voices, two DCOs a voice with the same ranges, waves, sync and metal cross mod, noise on DCO-2,
  the source mix, a four-step high-pass, a 24 dB resonant low-pass with envelope, LFO and pitch follow, one ADSR, the
  gate mode, an LFO with sine, square and random and a delay, chorus on or off, three bend ranges, hold, transpose,
  and a 128-step polyphonic sequencer with rests and ties.
* **Modelled, not measured:** the filter's character, the chorus's timing, the envelope curves and the oscillator
  levels. They follow the published behaviour of this kind of circuit.
* **Added:** unison, solo, glide, velocity, drift, the mod wheel vibrato, the arpeggiator (the original has none), and
  tempo sync for the sequencer.
* **Left out:** the original's tape interface and its programmer port. Its factory sounds are not
  copied. The 22 presets are new.

## Tested on

From [tested.json](tested.json): no MPC tests yet. Every build passes the SDK's validator and its MPC host
simulator, and the tests in this repo.

## Build from source

Put this folder in the `plugins/` folder of Akai's MPC Plugin SDK. With Python and Pillow installed, run
`python tools/build_all.py`. The output is `build/GreasyCratez - VST - Juicez`, and the zip is in `dist/`.

`python tools/build_all.py test` runs only the sound engine tests. On Linux or WSL, `tools/check_linux.sh` also runs
them under AddressSanitizer and runs the end-to-end test of the built plugin, which checks among other things that
the MPC's knobs follow a preset picked from its PRESET menu.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez).

## Licence

MIT, see [LICENSE](LICENSE). All DSP is original. The skin font, Barlow Semi Condensed, uses the SIL Open Font
License ([tools/fonts/OFL.txt](tools/fonts/OFL.txt)). Built with Akai's MPC Plugin SDK.

## Changes

* **0.1.0** First release.

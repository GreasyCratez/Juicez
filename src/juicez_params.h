// juicez_params.h - Juicez parameter list, shared by the plugin, the tests and (mirrored) tools/make_skin.py.
//
// SPDX-License-Identifier: MIT
//
// ORDER AND IDS ARE FROZEN once anyone has a project: only append at the end (before kNumParams).
// Panel parameters keep the original instrument's controls and switch positions; the ones marked "extra" are
// plugin-only (the original has no velocity, glide, unison or arpeggiator).
#pragma once

namespace jcz {

enum Param : int
{
    kVolume = 0,     // parameter 0: harmless, the host nudges it on every load
    // DCO-1
    kD1Range, kD1Wave,
    // DCO-2
    kD2Range, kD2Wave, kXMod, kD2Tune, kD2Fine,
    // DCO modulation (shared by both DCOs, as on the programmer)
    kDcoLfo, kDcoEnv, kDcoEnvPol, kDcoModTo,
    // VCF
    kMix, kHpf, kCutoff, kReso, kVcfEnv, kVcfEnvPol, kVcfLfo, kKeyFollow,
    // VCA
    kVcaMode, kVcaLevel,
    // ENV (one ADSR drives DCO, VCF and VCA)
    kAttack, kDecay, kSustain, kRelease,
    // LFO
    kLfoWave, kLfoDelay, kLfoRate,
    // performance
    kChorus, kBendRange, kModWheel, kHold, kTranspose,
    // extras
    kVoiceMode, kGlide, kUniDetune, kDrift, kVelocity,
    // arpeggiator (extra)
    kArp, kArpRate, kArpOct, kArpGate,
    // sequencer (the original's polyphonic step memory)
    kSeqMode, kSeqRate, kSeqRest, kSeqTie,
    kNumParams
};

enum class Kind { Knob, Choice, Bool, Int };

struct ParamDef
{
    const char* id;
    const char* name;
    Kind kind;
    int lo, hi, def;
    const char* choices[8];
};

// Knobs run 0..127 like the original's programmer (and its MIDI). Ints are plain values.
static const ParamDef kDefs[kNumParams] = {
    { "volume", "Volume", Kind::Knob, 0, 127, 100, {} },
    { "d1_range", "DCO1 Range", Kind::Choice, 0, 2, 1, { "16'", "8'", "4'" } },
    { "d1_wave", "DCO1 Wave", Kind::Choice, 0, 2, 0, { "Saw", "Pulse", "Square" } },
    { "d2_range", "DCO2 Range", Kind::Choice, 0, 2, 1, { "16'", "8'", "4'" } },
    { "d2_wave", "DCO2 Wave", Kind::Choice, 0, 3, 0, { "Saw", "Pulse", "Square", "Noise" } },
    { "xmod", "Cross Mod", Kind::Choice, 0, 2, 0, { "Off", "Sync", "Metal" } },
    { "d2_tune", "DCO2 Tune", Kind::Int, -12, 12, 0, {} },
    { "d2_fine", "DCO2 Fine", Kind::Knob, 0, 127, 70, {} },
    { "dco_lfo", "DCO LFO", Kind::Knob, 0, 127, 0, {} },
    { "dco_env", "DCO Env", Kind::Knob, 0, 127, 0, {} },
    { "dco_envpol", "DCO Env Pol", Kind::Choice, 0, 1, 0, { "+", "-" } },
    { "dco_modto", "DCO Mod To", Kind::Choice, 0, 1, 0, { "Both", "DCO2" } },
    { "mix", "Source Mix", Kind::Knob, 0, 127, 64, {} },
    { "hpf", "HPF", Kind::Choice, 0, 3, 0, { "0", "1", "2", "3" } },
    { "cutoff", "Cutoff", Kind::Knob, 0, 127, 88, {} },
    { "reso", "Resonance", Kind::Knob, 0, 127, 16, {} },
    { "vcf_env", "VCF Env", Kind::Knob, 0, 127, 36, {} },
    { "vcf_envpol", "VCF Env Pol", Kind::Choice, 0, 1, 0, { "+", "-" } },
    { "vcf_lfo", "VCF LFO", Kind::Knob, 0, 127, 0, {} },
    { "keyfollow", "Pitch Follow", Kind::Knob, 0, 127, 64, {} },
    { "vca_mode", "VCA Mode", Kind::Choice, 0, 1, 0, { "Env", "Gate" } },
    { "vca_level", "VCA Level", Kind::Knob, 0, 127, 96, {} },
    { "attack", "Attack", Kind::Knob, 0, 127, 2, {} },
    { "decay", "Decay", Kind::Knob, 0, 127, 64, {} },
    { "sustain", "Sustain", Kind::Knob, 0, 127, 90, {} },
    { "release", "Release", Kind::Knob, 0, 127, 40, {} },
    { "lfo_wave", "LFO Wave", Kind::Choice, 0, 2, 0, { "Sine", "Square", "Random" } },
    { "lfo_delay", "LFO Delay", Kind::Knob, 0, 127, 0, {} },
    { "lfo_rate", "LFO Rate", Kind::Knob, 0, 127, 64, {} },
    { "chorus", "Chorus", Kind::Bool, 0, 1, 1, { "Off", "On" } },
    { "bend", "Bend Range", Kind::Choice, 0, 2, 1, { "Narrow", "Mid", "Wide" } },
    { "modwheel", "Mod Wheel", Kind::Knob, 0, 127, 48, {} },
    { "hold", "Hold", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "transpose", "Transpose", Kind::Int, -24, 24, 0, {} },
    { "voicemode", "Voice Mode", Kind::Choice, 0, 2, 0, { "Poly", "Unison", "Solo" } },
    { "glide", "Glide", Kind::Knob, 0, 127, 0, {} },
    { "unidetune", "Uni Detune", Kind::Knob, 0, 127, 24, {} },
    { "drift", "Drift", Kind::Knob, 0, 127, 24, {} },
    { "velocity", "Velocity", Kind::Knob, 0, 127, 0, {} },
    { "arp", "Arp", Kind::Choice, 0, 5, 0, { "Off", "Up", "Down", "Up+Dn", "Random", "Played" } },
    { "arp_rate", "Arp Rate", Kind::Choice, 0, 6, 3, { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/8D" } },
    { "arp_oct", "Arp Octaves", Kind::Int, 1, 4, 1, {} },
    { "arp_gate", "Arp Gate", Kind::Knob, 0, 127, 80, {} },
    { "seq_mode", "Sequencer", Kind::Choice, 0, 2, 0, { "Off", "Write", "Play" } },
    { "seq_rate", "Seq Rate", Kind::Choice, 0, 6, 3, { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/8D" } },
    { "seq_rest", "Seq Rest", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "seq_tie", "Seq Tie", Kind::Bool, 0, 1, 0, { "Off", "On" } },
};

// Length of each rate choice in quarter notes.
static const double kRateQN[7] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.75 };

}  // namespace jcz

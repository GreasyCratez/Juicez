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
    // ---- 0.3.0: the rest of the programmer (PG-200) and a modern programmer's extras. Appended: order is frozen. ----
    // per-DCO modulation switches, as on the real programmer (the old DCO Mod To still works: DCO-2 only = DCO-1 off)
    kD1Lfo, kD1Env, kD2Lfo, kD2Env,
    // pulse width and its modulation (the original's pulse is fixed; this is the modded-unit extra)
    kD1Pw, kD2Pw, kPwmDepth, kPwmSrc,
    // ENV-2 (for the VCA, or as a mod source) and how the voice uses its envelopes
    kE2Attack, kE2Decay, kE2Sustain, kE2Release, kVcaEnv,
    kLfoSync, kVelDest, kKeyAssign,
    // two ASSIGN slots: a performance source to any of ten destinations, bipolar amount
    kAsg1Src, kAsg1Dst, kAsg1Amt, kAsg2Src, kAsg2Dst, kAsg2Amt,
    // chord memory, the patch generator and the patch memory browser
    kChord, kGenType, kGenerate, kPatch, kPatchPrev, kPatchNext,
    // sequencer editor: cursor, edit (step entry), and one-touch edits
    kSeqStep, kSeqEdit, kStepUp, kStepDown, kStepOctUp, kStepOctDown, kStepRest, kStepTie, kStepIns, kStepDel, kSeqGate,
    // read-only text lines for the SEQ and PATCH pages' displays (their value is ignored; the text is the content)
    kSeqView0, kSeqView1, kSeqView2, kSeqView3, kSeqView4, kSeqView5, kSeqView6, kSeqView7, kSeqInfo, kPatchInfo,
    // the strip of sixteen on the SEQ page: steps 9-16 of the page shown (1-8 are kSeqView0..7), and the step playing
    // now (0 = none on this page, 1-16 = its place on the strip; the plugin writes it, the skin lights a lamp)
    kSeqView8, kSeqView9, kSeqView10, kSeqView11, kSeqView12, kSeqView13, kSeqView14, kSeqView15, kSeqHead,
    // ---- 0.4.0: the output stage. Brilliance is the original's tone control beside Volume (centre = flat);
    // Circuit Mod and Condition are extras (moving analog instability, and an aged unit's dull, driven, hissy output).
    kBrilliance, kCircuitMod, kCondition,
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
    // 0.3.0
    { "d1_lfo", "DCO1 LFO", Kind::Bool, 0, 1, 1, { "Off", "On" } },
    { "d1_env", "DCO1 ENV", Kind::Bool, 0, 1, 1, { "Off", "On" } },
    { "d2_lfo", "DCO2 LFO", Kind::Bool, 0, 1, 1, { "Off", "On" } },
    { "d2_env", "DCO2 ENV", Kind::Bool, 0, 1, 1, { "Off", "On" } },
    { "d1_pw", "DCO1 PW", Kind::Knob, 0, 127, 65, {} },
    { "d2_pw", "DCO2 PW", Kind::Knob, 0, 127, 65, {} },
    { "pwm", "PWM Depth", Kind::Knob, 0, 127, 0, {} },
    { "pwm_src", "PWM Source", Kind::Choice, 0, 2, 0, { "LFO", "ENV-1", "ENV-2" } },
    { "e2_attack", "ENV2 Attack", Kind::Knob, 0, 127, 2, {} },
    { "e2_decay", "ENV2 Decay", Kind::Knob, 0, 127, 64, {} },
    { "e2_sustain", "ENV2 Sustain", Kind::Knob, 0, 127, 100, {} },
    { "e2_release", "ENV2 Release", Kind::Knob, 0, 127, 40, {} },
    { "vca_env", "VCA Env", Kind::Choice, 0, 1, 0, { "ENV-1", "ENV-2" } },
    { "lfo_sync", "LFO Sync", Kind::Choice, 0, 1, 0, { "Free", "Key" } },
    { "vel_dest", "Vel Dest", Kind::Choice, 0, 2, 0, { "Both", "VCF", "VCA" } },
    { "key_assign", "Key Assign", Kind::Choice, 0, 2, 0, { "Poly 1", "Rotary", "Poly 2" } },
    { "asg1_src", "Assign1 Src", Kind::Choice, 0, 5, 0, { "Off", "Wheel", "Press", "Velocity", "Expr", "Breath" } },
    { "asg1_dst", "Assign1 Dst", Kind::Choice, 0, 9, 0, {} },
    { "asg1_amt", "Assign1 Amt", Kind::Knob, 0, 127, 96, {} },
    { "asg2_src", "Assign2 Src", Kind::Choice, 0, 5, 0, { "Off", "Wheel", "Press", "Velocity", "Expr", "Breath" } },
    { "asg2_dst", "Assign2 Dst", Kind::Choice, 0, 9, 3, {} },
    { "asg2_amt", "Assign2 Amt", Kind::Knob, 0, 127, 96, {} },
    { "chord", "Chord", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "gen_type", "Gen Type", Kind::Choice, 0, 9, 0, {} },
    { "generate", "Generate", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "patch", "Patch", Kind::Int, 0, 511, 0, {} },
    { "patch_prev", "Patch Prev", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "patch_next", "Patch Next", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "seq_step", "Seq Step", Kind::Int, 1, 128, 1, {} },
    { "seq_edit", "Seq Edit", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_up", "Step Up", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_down", "Step Down", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_octup", "Step Oct Up", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_octdn", "Step Oct Down", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_rest", "Step Rest", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_tie", "Step Tie", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_ins", "Step Insert", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "step_del", "Step Delete", Kind::Bool, 0, 1, 0, { "Off", "On" } },
    { "seq_gate", "Seq Gate", Kind::Knob, 0, 127, 117, {} },
    { "seq_view0", "Seq Line 1", Kind::Int, 0, 1, 0, {} },
    { "seq_view1", "Seq Line 2", Kind::Int, 0, 1, 0, {} },
    { "seq_view2", "Seq Line 3", Kind::Int, 0, 1, 0, {} },
    { "seq_view3", "Seq Line 4", Kind::Int, 0, 1, 0, {} },
    { "seq_view4", "Seq Line 5", Kind::Int, 0, 1, 0, {} },
    { "seq_view5", "Seq Line 6", Kind::Int, 0, 1, 0, {} },
    { "seq_view6", "Seq Line 7", Kind::Int, 0, 1, 0, {} },
    { "seq_view7", "Seq Line 8", Kind::Int, 0, 1, 0, {} },
    { "seq_info", "Seq Info", Kind::Int, 0, 1, 0, {} },
    { "patch_info", "Patch Info", Kind::Int, 0, 1, 0, {} },
    { "seq_view8", "Seq Line 9", Kind::Int, 0, 1, 0, {} },
    { "seq_view9", "Seq Line 10", Kind::Int, 0, 1, 0, {} },
    { "seq_view10", "Seq Line 11", Kind::Int, 0, 1, 0, {} },
    { "seq_view11", "Seq Line 12", Kind::Int, 0, 1, 0, {} },
    { "seq_view12", "Seq Line 13", Kind::Int, 0, 1, 0, {} },
    { "seq_view13", "Seq Line 14", Kind::Int, 0, 1, 0, {} },
    { "seq_view14", "Seq Line 15", Kind::Int, 0, 1, 0, {} },
    { "seq_view15", "Seq Line 16", Kind::Int, 0, 1, 0, {} },
    { "seq_head", "Seq Head", Kind::Int, 0, 16, 0, {} },
    // 0.4.0 (defaults leave every earlier patch sounding as it did)
    { "brilliance", "Brilliance", Kind::Knob, 0, 127, 64, {} },
    { "circuit_mod", "Circuit Mod", Kind::Knob, 0, 127, 0, {} },
    { "condition", "Condition", Kind::Knob, 0, 127, 0, {} },
};

// Choice lists longer than ParamDef's eight slots
static const char* const kAsgDst[10] = { "Cutoff", "Resonance", "VCF Env", "VCF LFO", "Vibrato", "DCO2 Pitch", "Mix", "PWM",
                                         "VCA Level", "LFO Rate" };
static const char* const kGenTypes[10] = { "Any", "Bass", "Poly", "Pad", "Strings", "Brass", "Bells", "Keys", "Sync FX", "Init" };
inline const char* choiceName(int index, int k)
{
    if (index == kAsg1Dst || index == kAsg2Dst) return kAsgDst[k < 0 ? 0 : (k > 9 ? 9 : k)];
    if (index == kGenType) return kGenTypes[k < 0 ? 0 : (k > 9 ? 9 : k)];
    return kDefs[index].choices[k];
}

// What a patch carries. A patch pick (PATCH page or a JX-3P bank) sets these and leaves the rest alone: master volume
// stays where the player put it for imports, the arpeggiator, sequencer, assigns and the editor are performance state.
enum class Group { Tone, Perf, Ui };
inline Group groupOf(int i)
{
    if (i == kVolume) return Group::Tone;                       // factory programs level themselves (imports skip it)
    if (i >= kD1Range && i <= kRelease) return Group::Tone;
    if (i >= kLfoWave && i <= kChorus) return Group::Tone;
    if (i >= kVoiceMode && i <= kVelocity) return Group::Tone;
    if (i >= kD1Lfo && i <= kKeyAssign) return Group::Tone;
    if (i >= kChord && i <= kSeqGate) return Group::Ui;
    if (i >= kBrilliance) return Group::Tone;                   // 0.4.0 output stage: part of a patch
    if (i >= kSeqView0) return Group::Ui;
    return Group::Perf;                                          // bend, wheel, hold, transpose, arp, seq, assigns
}

// Length of each rate choice in quarter notes.
static const double kRateQN[7] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.75 };

}  // namespace jcz

// juicez_patchgen.h - the patch generator: a new tone at the touch of a button, guided by a category.
//
// SPDX-License-Identifier: MIT. Original rules written for Juicez.
//
// Realtime-safe (no allocation): the plugin runs it on the audio thread when GENERATE is touched, then reports the new
// values to the host. It writes only tone parameters (groupOf() == Tone), never Volume, the arpeggiator, the sequencer,
// the ASSIGN slots or the editor.
#pragma once

#include "juicez_params.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace jcz {

struct GenRng
{
    uint32_t s = 0x2545F491u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }               // 0..1
    float range(float lo, float hi) { return lo + (hi - lo) * uni(); }
    int pick(int n) { return (int)(next() % (uint32_t)n); }
    bool chance(float p) { return uni() < p; }
};

// v: plain values of every parameter (read and written). type: 0 Any .. 9 Init (kGenTypes).
inline void generatePatch(int type, GenRng& r, float* v)
{
    if (type <= 0 || type > 9) type = 1 + r.pick(8);                 // Any: one of the musical categories
    // start from Init for every tone parameter, keep Volume
    for (int i = 0; i < kNumParams; ++i)
        if (groupOf(i) == Group::Tone && i != kVolume) v[i] = (float)kDefs[i].def;
    auto K = [&](int i, float lo, float hi) { v[i] = (float)(int)r.range(lo, hi + 0.999f); };
    auto C = [&](int i, int n) { v[i] = (float)r.pick(n); };
    const float detune = r.chance(0.5f) ? r.range(66, 82) : r.range(46, 62);
    v[kD2Fine] = (float)(int)detune;
    v[kVelocity] = (float)(int)r.range(0, 60);
    switch (type)
    {
        case 1:   // Bass: low ranges, closed filter, short envelope, often solo with a touch of glide
            v[kD1Range] = 0; v[kD2Range] = (float)r.pick(2); C(kD1Wave, 3); C(kD2Wave, 3);
            v[kD2Tune] = r.chance(0.3f) ? -12.0f : 0.0f;
            K(kMix, 20, 90); K(kCutoff, 20, 52); K(kReso, 10, 80); K(kVcfEnv, 40, 95); K(kKeyFollow, 50, 100);
            K(kAttack, 0, 4); K(kDecay, 35, 75); K(kSustain, 0, 80); K(kRelease, 8, 30);
            v[kChorus] = r.chance(0.3f) ? 1.0f : 0.0f; v[kVcaLevel] = 118;
            if (r.chance(0.5f)) { v[kVoiceMode] = 2; K(kGlide, 0, 40); }
            break;
        case 2:   // Poly: bright-ish, medium envelope, chorus on
            C(kD1Wave, 3); C(kD2Wave, 3); v[kD2Range] = (float)(1 + r.pick(2));
            if (r.chance(0.25f)) v[kD2Tune] = r.chance(0.5f) ? 7.0f : 12.0f;
            K(kMix, 40, 90); K(kCutoff, 50, 85); K(kReso, 0, 50); K(kVcfEnv, 20, 70); K(kKeyFollow, 50, 96);
            K(kAttack, 0, 30); K(kDecay, 50, 90); K(kSustain, 40, 100); K(kRelease, 30, 70); v[kVcaLevel] = 100;
            break;
        case 3:   // Pad: slow attack, long release, LFO movement, sometimes PWM or a fifth
            C(kD1Wave, 3); C(kD2Wave, 3); v[kD1Range] = (float)r.pick(2); v[kD2Range] = 1;
            if (r.chance(0.3f)) v[kD2Tune] = 7;
            K(kMix, 40, 90); K(kCutoff, 45, 80); K(kReso, 0, 45); K(kVcfEnv, 0, 40); K(kVcfLfo, 0, 30);
            K(kAttack, 60, 100); K(kDecay, 80, 110); K(kSustain, 70, 120); K(kRelease, 70, 105);
            K(kLfoRate, 25, 60); K(kLfoDelay, 30, 90); K(kDcoLfo, 0, 14);
            if (r.chance(0.4f)) { v[kD1Wave] = 1; K(kPwmDepth, 30, 90); v[kPwmSrc] = 0; }
            v[kVcaLevel] = 102;
            break;
        case 4:   // Strings: saws, gentle LFO pitch after a delay, soft filter
            v[kD1Wave] = 0; v[kD2Wave] = 0; v[kD2Range] = (float)(1 + r.pick(2)); v[kD2Fine] = (float)(int)r.range(70, 84);
            K(kMix, 50, 80); K(kCutoff, 60, 82); K(kReso, 0, 20); K(kVcfEnv, 10, 30);
            K(kAttack, 55, 85); K(kDecay, 80, 100); K(kSustain, 100, 122); K(kRelease, 60, 90);
            K(kLfoRate, 55, 72); K(kLfoDelay, 50, 85); K(kDcoLfo, 8, 20); v[kVcaLevel] = 96;
            break;
        case 5:   // Brass: saws, filter envelope swell, a little bite
            v[kD1Wave] = 0; v[kD2Wave] = (float)r.pick(2);
            K(kMix, 40, 80); K(kCutoff, 38, 62); K(kReso, 8, 35); K(kVcfEnv, 50, 80); K(kKeyFollow, 60, 100);
            K(kAttack, 20, 45); K(kDecay, 55, 80); K(kSustain, 80, 105); K(kRelease, 30, 55);
            if (r.chance(0.3f)) { v[kDcoEnv] = (float)(int)r.range(10, 24); v[kD1Env] = 1; v[kD2Env] = 1; }
            v[kVcaLevel] = 100;
            break;
        case 6:   // Bells: metal or tuned DCO-2, no sustain, long ring
            v[kXMod] = r.chance(0.6f) ? 2.0f : 0.0f; v[kD1Wave] = 2; C(kD2Wave, 3); v[kD2Range] = 2;
            v[kD2Tune] = (float)(std::array<int, 6>{ 3, 5, 7, 9, 10, 12 }[r.pick(6)]);
            if (v[kXMod] == 2.0f) K(kMix, 12, 57); else K(kMix, 70, 115);   // metal lives on DCO-1
            K(kCutoff, 80, 110); K(kReso, 0, 25); K(kVcfEnv, 0, 30); v[kHpf] = (float)r.pick(3);
            v[kAttack] = 0; K(kDecay, 85, 110); v[kSustain] = 0; K(kRelease, 80, 108); v[kVcaLevel] = 98;
            break;
        case 7:   // Keys: plucked, percussive filter, velocity
            C(kD1Wave, 3); v[kD2Wave] = (float)r.pick(3); v[kD2Range] = (float)(1 + r.pick(2));
            K(kMix, 20, 70); K(kCutoff, 40, 70); K(kReso, 0, 55); K(kVcfEnv, 35, 75); K(kKeyFollow, 70, 110);
            v[kAttack] = 0; K(kDecay, 45, 85); K(kSustain, 0, 30); K(kRelease, 25, 60); K(kVelocity, 40, 90);
            if (r.chance(0.35f)) v[kHpf] = 1;
            v[kVcaLevel] = 106;
            break;
        case 8:   // Sync FX: sync with the envelope (or the LFO) sweeping DCO-2
            v[kXMod] = 1; C(kD1Wave, 3); C(kD2Wave, 3); v[kD2Range] = (float)(1 + r.pick(2)); K(kD2Tune, 0, 12);
            v[kD1Lfo] = 0; v[kD1Env] = 0; v[kD2Env] = 1; v[kD2Lfo] = r.chance(0.4f) ? 1.0f : 0.0f;
            K(kDcoEnv, 50, 95); K(kDcoLfo, 0, 40); K(kMix, 90, 127); K(kCutoff, 70, 105); K(kReso, 0, 40);
            K(kVcfEnv, 0, 40); K(kAttack, 0, 40); K(kDecay, 60, 95); K(kSustain, 20, 90); K(kRelease, 30, 80);
            K(kLfoRate, 20, 80); v[kVcaLevel] = 88;
            break;
        default:  // Init: plain saws, filter open, nothing moving
            v[kD1Wave] = 0; v[kD2Wave] = 0; v[kMix] = 64; v[kCutoff] = 100; v[kReso] = 0; v[kVcfEnv] = 0;
            v[kAttack] = 0; v[kDecay] = 64; v[kSustain] = 127; v[kRelease] = 30; v[kVcaLevel] = 96;
            break;
    }
    for (int i = 0; i < kNumParams; ++i)
        if (groupOf(i) == Group::Tone) v[i] = std::clamp(v[i], (float)kDefs[i].lo, (float)kDefs[i].hi);
}

}  // namespace jcz

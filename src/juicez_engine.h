// juicez_engine.h - the Juicez sound engine: six DCO voices, the 24 dB filter, one ADSR, the LFO and the chorus, plus
// the arpeggiator and the step sequencer that feed the voices. Header-only so the tests can drive it without a host.
//
// SPDX-License-Identifier: MIT. All code written for this project.
//
// Signal flow per voice (as on the original's block diagram):
//
//   DCO-1 (saw / pulse / square, 16' 8' 4') --+
//                                             +-- SOURCE MIX -- VCF (4-pole OTA low-pass, resonance) -- HPF (4 steps)
//   DCO-2 (saw / pulse / square / noise,   --+                   ^ cutoff + ENV (+/-) + LFO + pitch follow   |
//          synced to DCO-1, or metal: DCO-2 modulates DCO-1; tune, fine)                                           VCA (ENV or GATE)
//   pitch: key + range + bend + LFO + ENV (+/-), to both DCOs or DCO-2 only                                    |
//                                                                                     6 voices summed -> CHORUS -> L / R
//
// One LFO (sine / square / random) is shared by all voices (LFO SYNC Key: each voice runs its own, restarted at its
// key-on); each voice fades it in after the LFO DELAY time from its own key-on. ENV-1 drives the DCO pitch, the VCF
// and (in ENV mode) the VCA, as on the original. 0.3.0 adds what a modern programmer adds to the stock unit:
//   * an LFO and an ENV switch per DCO (the real programmer's four switches), pulse width per DCO and PWM;
//   * ENV-2, for the VCA (VCA ENV) or the PWM; key assign modes; velocity to VCF, VCA or both; LFO key sync;
//   * two ASSIGN slots (wheel, pressure, velocity, CC 11, CC 2 -> ten destinations), chord memory;
//   * sequencer edit operations (step entry at a cursor, nudge, rest, tie, insert, delete) for the SEQ page.
//
// Real-time rules: no allocation, locks or I/O in render(); every buffer is a fixed-size member. Expensive maths
// (exp2, tan, sin) runs at control rate, once every kCtl samples per voice.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "juicez_params.h"   // kRateQN

namespace jcz {

constexpr int kVoices = 6;
constexpr int kCtl = 16;                 // control-rate period in samples
constexpr int kMaxSteps = 128;           // sequencer memory, as on the original
constexpr int kStepNotes = 6;            // notes per step (six voices)
constexpr int kMaxHeld = 32;             // arpeggiator note list

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float fastTanh(float x)
{
    x = clampf(x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
inline float polyBlep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct Rng
{
    uint32_t s = 0x12345678u;
    uint32_t nextU() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float next() { return (float)(int32_t)nextU() * (1.0f / 2147483648.0f); }   // -1..1
};

// Every panel value, already in plain units. Filled once a block by the plugin (or a test).
struct Settings
{
    float volume = 100;
    int d1Range = 1, d1Wave = 0, d2Range = 1, d2Wave = 0, xmod = 0, d2Tune = 0;
    float d2Fine = 70;
    float dcoLfo = 0, dcoEnv = 0;
    int dcoEnvPol = 0, dcoModTo = 0;
    float mix = 64;
    int hpf = 0;
    float cutoff = 88, reso = 16, vcfEnv = 36;
    int vcfEnvPol = 0;
    float vcfLfo = 0, keyFollow = 64;
    int vcaMode = 0;
    float vcaLevel = 96;
    float attack = 2, decay = 64, sustain = 90, release = 40;
    int lfoWave = 0;
    float lfoDelay = 0, lfoRate = 64;
    bool chorus = true;
    int bendRange = 1;
    float modWheelDepth = 48;
    bool hold = false;
    int transpose = 0;
    int voiceMode = 0;
    float glide = 0, uniDetune = 24, drift = 24, velocity = 0;
    int arp = 0, arpRate = 3, arpOct = 1;
    float arpGate = 80;
    int seqMode = 0, seqRate = 3;
    // 0.3.0
    bool d1Lfo = true, d1Env = true, d2Lfo = true, d2Env = true;
    float d1Pw = 65, d2Pw = 65, pwm = 0;
    int pwmSrc = 0;
    float e2Attack = 2, e2Decay = 64, e2Sustain = 100, e2Release = 40;
    int vcaEnv = 0, lfoSync = 0, velDest = 0, keyAssign = 0;
    int asgSrc[2] = { 0, 0 }, asgDst[2] = { 0, 3 };
    float asgAmt[2] = { 96, 96 };
    bool chord = false, seqEdit = false;
    int seqCursor = 1;
    float seqGate = 117;
    // 0.4.0
    float brilliance = 64, circuitMod = 0, condition = 0;
};

// Every parameter's plain value (in parameter order) -> Settings. Shared by the plugin and the tests.
inline Settings settingsFrom(const float* v)
{
    auto I = [v](int i) { return (int)std::lround(v[i]); };
    auto B = [v](int i) { return v[i] >= 0.5f; };
    Settings s;
    s.volume = v[kVolume]; s.d1Range = I(kD1Range); s.d1Wave = I(kD1Wave); s.d2Range = I(kD2Range);
    s.d2Wave = I(kD2Wave); s.xmod = I(kXMod); s.d2Tune = I(kD2Tune); s.d2Fine = v[kD2Fine];
    s.dcoLfo = v[kDcoLfo]; s.dcoEnv = v[kDcoEnv]; s.dcoEnvPol = I(kDcoEnvPol); s.dcoModTo = I(kDcoModTo);
    s.mix = v[kMix]; s.hpf = I(kHpf); s.cutoff = v[kCutoff]; s.reso = v[kReso]; s.vcfEnv = v[kVcfEnv];
    s.vcfEnvPol = I(kVcfEnvPol); s.vcfLfo = v[kVcfLfo]; s.keyFollow = v[kKeyFollow]; s.vcaMode = I(kVcaMode);
    s.vcaLevel = v[kVcaLevel]; s.attack = v[kAttack]; s.decay = v[kDecay]; s.sustain = v[kSustain]; s.release = v[kRelease];
    s.lfoWave = I(kLfoWave); s.lfoDelay = v[kLfoDelay]; s.lfoRate = v[kLfoRate]; s.chorus = B(kChorus);
    s.bendRange = I(kBendRange); s.modWheelDepth = v[kModWheel]; s.hold = B(kHold); s.transpose = I(kTranspose);
    s.voiceMode = I(kVoiceMode); s.glide = v[kGlide]; s.uniDetune = v[kUniDetune]; s.drift = v[kDrift];
    s.velocity = v[kVelocity]; s.arp = I(kArp); s.arpRate = I(kArpRate); s.arpOct = I(kArpOct); s.arpGate = v[kArpGate];
    s.seqMode = I(kSeqMode); s.seqRate = I(kSeqRate);
    s.d1Lfo = B(kD1Lfo); s.d1Env = B(kD1Env); s.d2Lfo = B(kD2Lfo); s.d2Env = B(kD2Env);
    s.d1Pw = v[kD1Pw]; s.d2Pw = v[kD2Pw]; s.pwm = v[kPwmDepth]; s.pwmSrc = I(kPwmSrc);
    s.e2Attack = v[kE2Attack]; s.e2Decay = v[kE2Decay]; s.e2Sustain = v[kE2Sustain]; s.e2Release = v[kE2Release];
    s.vcaEnv = I(kVcaEnv); s.lfoSync = I(kLfoSync); s.velDest = I(kVelDest); s.keyAssign = I(kKeyAssign);
    s.asgSrc[0] = I(kAsg1Src); s.asgDst[0] = I(kAsg1Dst); s.asgAmt[0] = v[kAsg1Amt];
    s.asgSrc[1] = I(kAsg2Src); s.asgDst[1] = I(kAsg2Dst); s.asgAmt[1] = v[kAsg2Amt];
    s.chord = B(kChord); s.seqEdit = B(kSeqEdit); s.seqCursor = I(kSeqStep); s.seqGate = v[kSeqGate];
    s.brilliance = v[kBrilliance]; s.circuitMod = v[kCircuitMod]; s.condition = v[kCondition];
    return s;
}

// ---- small parts ----------------------------------------------------------------------------------------------
inline float envTimeMs(float v, float lo, float octaves) { return lo * std::exp2(v / 127.0f * octaves); }

struct Adsr
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float out = 0.0f, aCoef = 0.0f, dCoef = 0.0f, rCoef = 0.0f, sus = 0.0f;

    void set(float fs, float aMs, float dMs, float sLevel, float rMs)
    {
        auto coef = [fs](float ms, float shape) { return 1.0f - std::exp(-1.0f / std::max(1.0f, ms * 0.001f * fs / shape)); };
        aCoef = coef(aMs, 1.466f);   // charges toward 1.3: reaches 1.0 after aMs
        dCoef = coef(dMs, 4.0f);     // ~ -35 dB after the set time
        rCoef = coef(rMs, 4.0f);
        sus = sLevel;
    }
    void gateOn(bool legato) { if (!legato || stage == Idle || stage == Release) stage = Attack; }
    void gateOff() { if (stage != Idle) stage = Release; }
    void kill() { stage = Idle; out = 0.0f; }
    float tick()
    {
        switch (stage)
        {
            case Attack:
                out += (1.3f - out) * aCoef;
                if (out >= 1.0f) { out = 1.0f; stage = Decay; }
                break;
            case Decay:
                out += (sus - out) * dCoef;
                if (std::fabs(out - sus) < 1e-4f) { out = sus; stage = Sustain; }
                break;
            case Sustain: out = sus; break;
            case Release:
                out += (0.0f - out) * rCoef;
                if (out < 1e-5f) { out = 0.0f; stage = Idle; }
                break;
            case Idle: break;
        }
        return out;
    }
};

// ---- the voice ------------------------------------------------------------------------------------------------
struct Voice
{
    // assignment
    int note = -1;              // the sounding note (after arp/seq/transpose)
    int key = -1;               // the key that owns it (for note-off matching)
    bool gate = false;          // key (or hold) down
    bool sustained = false;     // released while Hold is on
    uint32_t age = 0;           // allocation order
    float vel = 1.0f;
    float pitch = 60.0f;        // current (glided) pitch in semitones
    float target = 60.0f;
    float detune = 0.0f;        // unison spread, semitones

    // per-voice tolerances (Drift)
    float driftPitch = 0, driftCut = 0, driftTime = 1.0f;

    // oscillators
    float ph1 = 0, ph2 = 0, inc1 = 0, inc2 = 0;
    float s[4] = { 0, 0, 0, 0 };   // filter states
    float hpState = 0;
    float G = 0.5f, k = 0.0f, gComp = 1.0f;
    float gateEnv = 0.0f;
    float lfoFade = 0.0f;       // 0..1 LFO DELAY fade-in
    float lfoClock = 0.0f;      // seconds since key-on
    float noiseLp = 0.0f;
    Adsr env, env2;
    bool useEnv2 = false;       // the VCA follows ENV-2 (set at control rate)
    float lfoPh = 0.0f, lfoHeld = 0.0f;   // own LFO (LFO SYNC Key)
    float pw1 = 0.27f, pw2 = 0.27f;       // pulse widths (control rate)
    float mixMod = 0.0f, lvlMod = 1.0f;   // ASSIGN on Mix and VCA Level (control rate)
    // Circuit Mod: each voice's own slow wander (pitch, cutoff), smoothed random targets at control rate
    float cmP = 0, cmC = 0, cmPT = 0, cmCT = 0, cmClock = 0;

    bool active() const { return (useEnv2 ? env2.stage : env.stage) != Adsr::Idle || gateEnv > 1e-5f; }
    void gateOnEnvs(bool legato) { env.gateOn(legato); env2.gateOn(legato); }
    void gateOffEnvs() { env.gateOff(); env2.gateOff(); }
    void killEnvs() { env.kill(); env2.kill(); }
    void reset()
    {
        note = key = -1; gate = sustained = false;
        ph1 = ph2 = 0; s[0] = s[1] = s[2] = s[3] = 0; hpState = 0; gateEnv = 0; killEnvs(); noiseLp = 0;
    }
};

// ---- chorus: two modulated delay taps on the mono voice sum, one per side, in opposite phase -------------------------
struct Chorus
{
    static constexpr int kLen = 4096;    // power of two, > 20 ms at 192 kHz is not needed: 44.1/48 kHz host
    float buf[kLen] = {};
    int w = 0;
    float ph = 0, inc = 0, lpL = 0, lpR = 0, lpA = 0.3f, fs = 44100.0f, mix = 0.0f;   // mix ramps on/off

    void prepare(float sr)
    {
        fs = sr;
        inc = 0.513f / sr;                                   // a slow triangle, about half a second
        lpA = 1.0f - std::exp(-2.0f * 3.14159265f * 7800.0f / sr);   // bucket-brigade top end
        std::memset(buf, 0, sizeof buf);
        w = 0; lpL = lpR = 0;
    }
    float tap(float ms) const
    {
        float d = ms * 0.001f * fs;
        float rp = (float)w - d;
        while (rp < 0) rp += kLen;
        int i0 = (int)rp;
        float fr = rp - (float)i0;
        float a = buf[i0 & (kLen - 1)], b = buf[(i0 + 1) & (kLen - 1)];
        return a + (b - a) * fr;
    }
    void process(const float* in, float* outL, float* outR, int n, bool on)
    {
        const float target = on ? 1.0f : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = in[i];
            buf[w] = x;
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
            const float tri = ph < 0.5f ? ph * 4.0f - 1.0f : 3.0f - ph * 4.0f;   // -1..1
            const float centre = 4.2f, depth = 1.9f;
            lpL += (tap(centre + depth * tri) - lpL) * lpA;
            lpR += (tap(centre - depth * tri) - lpR) * lpA;
            w = (w + 1) & (kLen - 1);
            mix += (target - mix) * 0.0015f;
            // dry plus the delayed copy on each side (the stereo spread comes from the opposite modulation)
            outL[i] = x * (1.0f - 0.30f * mix) + 0.80f * mix * fastTanh(lpL * 1.1f) * 0.91f;
            outR[i] = x * (1.0f - 0.30f * mix) + 0.80f * mix * fastTanh(lpR * 1.1f) * 0.91f;
        }
    }
};

// ---- the step sequencer's memory --------------------------------------------------------------------------------
struct Step
{
    int8_t n = 0;                 // number of notes; 0 = rest
    bool tie = false;             // holds the previous step's notes
    uint8_t notes[kStepNotes] = {};
};
struct Pattern
{
    int len = 0;
    Step steps[kMaxSteps];
};

// ---- the engine -------------------------------------------------------------------------------------------------
class Engine
{
public:
    Engine() { prepare(44100.0f); }

    void prepare(float sr)
    {
        fs_ = sr > 1000.0f ? sr : 44100.0f;
        chorus_.prepare(fs_);
        for (auto& v : voices_) v.reset();
        for (int i = 0; i < kVoices; ++i) seedDrift(voices_[i], i);
        lfoPh_ = 0; lfoOut_ = 0; lfoHeld_ = 0;
        dcBlock_ = 0; dcPrev_ = 0;
        condLp_ = hissAct_ = tiltLp_ = 0;
        tiltA_ = 1.0f - std::exp(-2.0f * 3.14159265f * 1500.0f / fs_);
        hissRng_.s = 0xC0FFEE11u; cmRng_.s = 0x5EED1234u;
        heldN_ = 0; arpIdx_ = -1; arpDir_ = 1; arpNote_ = -1; arpGateLeft_ = 0; stepClock_ = 0;
        seqPos_ = -1; seqKey_ = -1; seqGateLeft_ = 0; seqNotesN_ = 0;
        stepPhase_ = -1.0;
        hpCoefFor(0);
    }

    void set(const Settings& s) { s_ = s; }
    const Settings& settings() const { return s_; }

    // MIDI-level input (the plugin forwards the track's events here, sample-accurate)
    void noteOn(int key, int vel)
    {
        keyDown(key);
        lastVel_ = vel / 127.0f;
        // the notes this key plays: itself, or the chord memory built on it
        int notes[kStepNotes];
        const int n = chordNotes(key, notes);
        if (s_.seqEdit)                                   // SEQ page, EDIT on: the key enters the step at the cursor
        {
            for (int i = 0; i < n; ++i) editEnter(notes[i]);
            for (int i = 0; i < n; ++i) startNote(key, notes[i], vel / 127.0f);   // and sounds, so you hear what you enter
            return;
        }
        if (s_.seqMode == 1) for (int i = 0; i < n; ++i) writeSeqNote(notes[i]);
        if (s_.seqMode == 2 && pattern_.len > 0) { seqKeyDown(key); return; }
        if (s_.arp != 0) { for (int i = 0; i < n; ++i) arpKeyDown(notes[i]); return; }
        for (int i = 0; i < n; ++i) startNote(key, notes[i], vel / 127.0f);
    }
    void noteOff(int key)
    {
        keyUp(key);
        if (s_.seqEdit) { releaseKey(key); return; }
        if (s_.seqMode == 2 && pattern_.len > 0) { seqKeyUp(key); return; }
        if (s_.arp != 0)
        {
            int notes[kStepNotes];
            const int n = chordNotes(key, notes);
            for (int i = 0; i < n; ++i) arpKeyUp(notes[i]);
            return;
        }
        releaseKey(key);
    }
    void pitchBend(int v) { bend_ = clampf((float)v / 8192.0f, -1.0f, 1.0f); }
    void modWheel(int v) { wheel_ = (float)v / 127.0f; }
    void pressure(int v) { press_ = (float)v / 127.0f; }
    void controller(int cc, int v)
    {
        if (cc == 11) expr_ = (float)v / 127.0f;
        else if (cc == 2) breath_ = (float)v / 127.0f;
    }
    void holdPedal(bool on) { pedal_ = on; if (!holdOn()) releaseSustained(); }
    void allNotesOff()
    {
        for (auto& v : voices_) { v.gate = false; v.sustained = false; v.gateOffEnvs(); }
        heldN_ = 0; arpNote_ = -1; seqKey_ = -1; seqPos_ = -1; seqNotesN_ = 0; downN_ = 0; monoN_ = 0;
    }

    // ---- chord memory (the plugin calls learnChord when the CHORD switch turns on) ----
    // Holding two or more keys while switching CHORD on stores them, built on the lowest; otherwise the stored chord
    // stays. Default: a major triad.
    bool learnChord()
    {
        if (downN_ < 2) return false;
        int k[kMaxHeld];
        std::copy(down_, down_ + downN_, k);
        std::sort(k, k + downN_);
        chordN_ = 0;
        for (int i = 0; i < downN_ && chordN_ < kStepNotes; ++i)
            if (k[i] - k[0] <= 36) chord_[chordN_++] = (int8_t)(k[i] - k[0]);
        ++patternVersion_;
        return true;
    }
    int chordSize() const { return chordN_; }
    int chordOffset(int i) const { return chord_[std::clamp(i, 0, kStepNotes - 1)]; }
    void setChord(const int8_t* offs, int n)
    {
        chordN_ = std::clamp(n, 1, kStepNotes);
        for (int i = 0; i < chordN_; ++i) chord_[i] = (int8_t)std::clamp((int)offs[i], 0, 36);
        chord_[0] = 0;
    }

    // ---- sequencer editor (SEQ page). Steps are 0-based here; the cursor parameter is 1-based. ----
    // A cursor past the last step is the append position.
    void stepNudge(int i, int semis)
    {
        editIdx_ = -1;                                      // an edit ends a chord being entered
        if (i < 0 || i >= pattern_.len) return;
        Step& st = pattern_.steps[i];
        if (st.tie || st.n == 0) return;
        for (int k = 0; k < st.n; ++k)
        {
            const int v = (int)st.notes[k] + semis;
            if (v < 0 || v > 127) return;                       // the whole chord moves, or nothing does
        }
        for (int k = 0; k < st.n; ++k) st.notes[k] = (uint8_t)((int)st.notes[k] + semis);
        ++patternVersion_;
    }
    // A step picked past the end of the pattern: the steps between become rests, up to one strip of sixteen. Further
    // out the edit lands at the end of the pattern instead. Returns the step to write.
    int padTo(int i)
    {
        if (i <= pattern_.len) return i;
        if (i >= kMaxSteps || i - pattern_.len > 16) return pattern_.len;
        while (pattern_.len < i) pattern_.steps[pattern_.len++] = Step();
        return i;
    }
    void stepRest(int i)
    {
        editIdx_ = -1;                                      // an edit ends a chord being entered
        if (i >= 0) i = padTo(i);
        if (i < 0 || i > pattern_.len || i >= kMaxSteps) return;
        pattern_.steps[i] = Step();
        if (i == pattern_.len) ++pattern_.len;
        ++patternVersion_;
    }
    void stepTie(int i)
    {
        editIdx_ = -1;                                      // an edit ends a chord being entered
        if (i > 0) i = padTo(i);
        if (i <= 0 || i > pattern_.len || i >= kMaxSteps) return;   // the first step has nothing to hold
        Step st; st.tie = true;
        pattern_.steps[i] = st;
        if (i == pattern_.len) ++pattern_.len;
        ++patternVersion_;
    }
    void stepInsert(int i)                                         // a copy of the step at the cursor (a rest at the end)
    {
        editIdx_ = -1;                                      // an edit ends a chord being entered
        if (i < 0 || i > pattern_.len || pattern_.len >= kMaxSteps) return;
        const Step copy = i < pattern_.len ? pattern_.steps[i] : Step();
        for (int k = pattern_.len; k > i; --k) pattern_.steps[k] = pattern_.steps[k - 1];
        pattern_.steps[i] = copy;
        ++pattern_.len;
        if (i == 0) pattern_.steps[0].tie = false;
        ++patternVersion_;
    }
    void stepDelete(int i)
    {
        editIdx_ = -1;                                      // an edit ends a chord being entered
        if (i < 0 || i >= pattern_.len) return;
        for (int k = i; k < pattern_.len - 1; ++k) pattern_.steps[k] = pattern_.steps[k + 1];
        --pattern_.len;
        if (pattern_.len > 0 && pattern_.steps[0].tie) pattern_.steps[0] = Step();
        if (seqPos_ >= pattern_.len) seqPos_ = -1;
        ++patternVersion_;
    }
    // Step entry: the first key of a chord replaces the step at the cursor; keys within 40 ms join it.
    // takeEditAdvance() tells the plugin to move its cursor on by one (it owns the cursor parameter).
    int takeEditAdvance() { const int a = editAdvance_; editAdvance_ = 0; return a; }
    int lastEditStep() const { return editIdx_; }
    uint32_t patternVersion() const { return patternVersion_; }
    int seqPlayStep() const { return (s_.seqMode == 2 && seqKey_ >= 0) ? seqPos_ : -1; }
    // called by the plugin when the Hold switch changes (the pedal and the switch are or'ed)
    void holdChanged() { if (!holdOn()) { releaseSustained(); if (s_.arp != 0) arpPrune(); } }

    // sequencer editing (Write mode)
    void clearPattern() { pattern_.len = 0; writeChordAt_ = -1000000; ++patternVersion_; }
    void writeRest()
    {
        if (pattern_.len < kMaxSteps) { pattern_.steps[pattern_.len] = Step(); ++pattern_.len; }
        writeChordAt_ = -1000000; ++patternVersion_;
    }
    void writeTie()
    {
        if (pattern_.len < kMaxSteps && pattern_.len > 0) { Step st; st.tie = true; pattern_.steps[pattern_.len++] = st; }
        writeChordAt_ = -1000000; ++patternVersion_;
    }
    const Pattern& pattern() const { return pattern_; }
    void setPattern(const Pattern& p)
    {
        pattern_ = p; pattern_.len = std::clamp(pattern_.len, 0, kMaxSteps); seqPos_ = -1; ++patternVersion_;
    }

    // transport for arp / seq timing
    void setTransport(bool playing, double ppq, double bpm)
    {
        playing_ = playing; ppq_ = ppq; bpm_ = bpm > 20.0 ? bpm : 120.0;
    }

    int activeVoices() const { int n = 0; for (auto& v : voices_) n += v.active() ? 1 : 0; return n; }
    const Voice& voice(int i) const { return voices_[i]; }

    // Render n frames (n <= 4096) into L/R. The buffers are overwritten.
    void render(float* outL, float* outR, int n)
    {
        updateStatic();
        int done = 0;
        while (done < n)
        {
            const int m = std::min(kCtl, n - done);
            clockTick(m);
            controlTick(m);
            float* mono = mono_ + done;
            std::fill(mono, mono + m, 0.0f);
            for (auto& v : voices_)
                if (v.active()) renderVoice(v, mono, m);
            done += m;
        }
        // DC block + level, then the chorus makes the stereo pair
        const float vol = (s_.volume / 127.0f) * (s_.volume / 127.0f) * 0.25f;
        for (int i = 0; i < n; ++i)
        {
            const float x = mono_[i] * vol;
            const float y = x - dcPrev_ + 0.9995f * dcBlock_;
            dcPrev_ = x; dcBlock_ = y;
            mono_[i] = y;
        }
        outputStage(mono_, n);
        chorus_.process(mono_, outL, outR, n, s_.chorus);
        for (int i = 0; i < n; ++i)
        {
            outL[i] = softClip(outL[i]);
            outR[i] = softClip(outR[i]);
        }
    }

private:
    static float softClip(float x) { return std::fabs(x) < 0.9f ? x : (x > 0 ? 0.9f + 0.1f * fastTanh((x - 0.9f) * 10.0f) : -0.9f - 0.1f * fastTanh((-x - 0.9f) * 10.0f)); }

    bool holdOn() const { return pedal_ || s_.hold; }

    // ---- 0.4.0 output stage, on the mono sum before the chorus ----
    // Condition (0 = a new unit): the worn output of an old one. The top end closes (one pole, 20 kHz down to 5 kHz),
    // the stage drives into a soft clip (level held about the same), and a little hiss rises while notes sound.
    // Brilliance (centre = flat): the front panel's tone control, a tilt about 1.5 kHz, +/-10 dB treble, -/+2 dB bass.
    void outputStage(float* x, int n)
    {
        const float c = s_.condition / 127.0f;
        const float b = clampf((s_.brilliance - 64.0f) / 63.0f, -1.0f, 1.0f);
        const float gh = std::pow(10.0f, b * 0.5f), gl = std::pow(10.0f, -b * 0.1f);
        const float drive = 1.0f + 3.0f * c * c, makeup = (1.0f + 0.55f * c * c) / drive;
        const float lpA = 1.0f - std::exp(-2.0f * 3.14159265f * std::min(20000.0f * std::exp2(-2.0f * c), 0.45f * fs_) / fs_);
        const float hiss = 0.0022f * c * c;
        bool any = false;
        for (const auto& v : voices_) any |= v.active();
        const float actT = any ? 1.0f : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float y = x[i];
            if (c > 0.0f)
            {
                y = fastTanh(y * drive) * makeup;
                condLp_ += (y - condLp_) * lpA;
                y = condLp_;
                hissAct_ += (actT - hissAct_) * 0.0002f;
                y += hiss * hissAct_ * hissRng_.next();
            }
            else { condLp_ = y; hissAct_ = 0.0f; }
            tiltLp_ += (y - tiltLp_) * tiltA_;
            x[i] = tiltLp_ * gl + (y - tiltLp_) * gh;
        }
    }

    void seedDrift(Voice& v, int i)
    {
        Rng r; r.s = 0x9E3779B9u * (uint32_t)(i + 1) + 77u;
        v.driftPitch = r.next(); v.driftCut = r.next(); v.driftTime = r.next();
    }

    // ---- held keys (for chord learning) ----
    int down_[kMaxHeld] = {};
    int downN_ = 0;
    void keyDown(int key)
    {
        for (int i = 0; i < downN_; ++i) if (down_[i] == key) return;
        if (downN_ < kMaxHeld) down_[downN_++] = key;
    }
    void keyUp(int key)
    {
        for (int i = 0; i < downN_; ++i)
            if (down_[i] == key) { std::copy(down_ + i + 1, down_ + downN_, down_ + i); --downN_; return; }
    }

    // ---- chord memory ----
    int8_t chord_[kStepNotes] = { 0, 4, 7, 0, 0, 0 };
    int chordN_ = 3;
    int chordNotes(int key, int* out) const
    {
        if (!s_.chord) { out[0] = key; return 1; }
        int n = 0;
        for (int i = 0; i < chordN_; ++i)
        {
            const int k = key + chord_[i];
            if (k >= 0 && k <= 127) out[n++] = k;
        }
        if (n == 0) { out[0] = key; n = 1; }
        return n;
    }

    // ---- step entry (SEQ page) ----
    int editIdx_ = -1, editAdvance_ = 0;
    int64_t editAt_ = -1000000;
    uint32_t patternVersion_ = 1;
    void editEnter(int note)
    {
        const bool sameChord = editIdx_ >= 0 && editIdx_ < pattern_.len && sampleNow_ - editAt_ < (int64_t)(0.040f * fs_);
        if (sameChord)
        {
            Step& st = pattern_.steps[editIdx_];
            for (int k = 0; k < st.n; ++k) if (st.notes[k] == note) return;
            if (!st.tie && st.n < kStepNotes) { st.notes[st.n++] = (uint8_t)note; ++patternVersion_; }
            return;
        }
        int i = std::clamp(s_.seqCursor - 1, 0, kMaxSteps - 1);
        i = padTo(i);
        if (i >= kMaxSteps) return;
        Step st; st.n = 1; st.notes[0] = (uint8_t)note;
        pattern_.steps[i] = st;
        if (i == pattern_.len) ++pattern_.len;
        editIdx_ = i; editAt_ = sampleNow_; ++editAdvance_; ++patternVersion_;
    }

    // ---- voice assignment ----
    // Poly 1: the voice released longest ago (the original's normal mode). Rotary: the next voice in turn, so a
    // release tail keeps ringing. Poly 2: always the lowest free voice, so a repeated note reuses the same voice.
    int rotor_ = 0;
    Voice* findVoice(int key, int note)
    {
        // a voice already on this key and note is reused (same as pressing it again on the original); Rotary only
        // reuses one whose key is still down
        for (auto& v : voices_)
            if (v.key == key && v.note == note && (s_.keyAssign == 1 ? v.gate : v.active())) return &v;
        Voice* best = nullptr;
        if (s_.keyAssign == 1)
        {
            for (int k = 0; k < kVoices; ++k)
            {
                Voice& v = voices_[(rotor_ + k) % kVoices];
                if (!v.gate) { rotor_ = (rotor_ + k + 1) % kVoices; return &v; }
            }
            Voice& v = voices_[rotor_];
            rotor_ = (rotor_ + 1) % kVoices;
            return &v;
        }
        if (s_.keyAssign == 2)
        {
            for (auto& v : voices_) if (!v.gate) return &v;        // the lowest voice whose key is up, tail or not
            for (auto& v : voices_) if (best == nullptr || v.age < best->age) best = &v;
            return best;
        }
        for (auto& v : voices_)       // free voice, the one released longest ago
            if (!v.active() && (best == nullptr || v.age < best->age)) best = &v;
        if (best) return best;
        for (auto& v : voices_)       // a released voice, oldest first
            if (!v.gate && (best == nullptr || v.age < best->age)) best = &v;
        if (best) return best;
        for (auto& v : voices_)       // steal the oldest
            if (best == nullptr || v.age < best->age) best = &v;
        return best;
    }

    void triggerVoice(Voice& v, int key, int note, float vel, float detune, bool legato, float from)
    {
        const bool wasActive = v.active();
        v.key = key; v.note = note; v.vel = vel; v.gate = true; v.sustained = false; v.age = ++ageCounter_;
        v.target = (float)note;
        v.detune = detune;
        if (!wasActive || s_.glide <= 0.0f) v.pitch = (from >= 0.0f && s_.glide > 0.0f) ? from : (float)note;
        if (!legato)
        {
            v.lfoClock = 0.0f; v.lfoFade = s_.lfoDelay > 0 ? 0.0f : 1.0f;
            if (s_.lfoSync == 1) { v.lfoPh = 0.0f; v.lfoHeld = lfoRng_.next(); }
        }
        // The original's DCOs are free-running counters: a key-on does not reset them, so every note starts at a
        // different point of each cycle and DCO-1/DCO-2 meet at a different phase each time. A fresh voice gets a
        // random phase (no click: its envelope starts from zero); a voice that is still sounding keeps its own.
        if (!wasActive)
        {
            v.ph1 = 0.5f + 0.5f * phaseRng_.next();
            v.ph2 = 0.5f + 0.5f * phaseRng_.next();
            if (v.ph1 >= 1.0f) v.ph1 = 0.0f;
            if (v.ph2 >= 1.0f) v.ph2 = 0.0f;
        }
        v.useEnv2 = s_.vcaEnv == 1 && s_.vcaMode == 0;
        v.gateOnEnvs(legato);
        lastPitch_ = (float)note;
    }

    void startNote(int key, int note, float vel)
    {
        note = std::clamp(note + s_.transpose, 0, 127);
        if (s_.voiceMode == 1)          // unison: all six voices on the one note, spread around it
        {
            const bool legato = anyGate();
            const float from = lastPitch_;
            for (int i = 0; i < kVoices; ++i)
            {
                const float spread = (s_.uniDetune / 127.0f) * 0.30f;             // up to +/- 30 cents
                const float d = spread * ((float)i - 2.5f) / 2.5f;
                triggerVoice(voices_[i], key, note, vel, d, legato, from);
            }
            pushMono(key);
            return;
        }
        if (s_.voiceMode == 2)          // solo: one voice, last note wins, legato without a new attack
        {
            const bool legato = voices_[0].gate;
            triggerVoice(voices_[0], key, note, vel, 0.0f, legato, lastPitch_);
            for (int i = 1; i < kVoices; ++i) if (voices_[i].active()) voices_[i].gateOffEnvs();
            pushMono(key);
            return;
        }
        Voice* v = findVoice(key, note);
        if (v) triggerVoice(*v, key, note, vel, 0.0f, false, lastPitch_);
    }

    bool anyGate() const { for (auto& v : voices_) if (v.gate) return true; return false; }

    // mono/unison note stack (last-note priority)
    int monoStack_[16] = {};
    int monoN_ = 0;
    void pushMono(int key)
    {
        for (int i = 0; i < monoN_; ++i) if (monoStack_[i] == key) { std::copy(monoStack_ + i + 1, monoStack_ + monoN_, monoStack_ + i); --monoN_; break; }
        if (monoN_ == 16) { std::copy(monoStack_ + 1, monoStack_ + 16, monoStack_); --monoN_; }
        monoStack_[monoN_++] = key;
    }

    // keys 1000 (arpeggiator) and 2000.. (sequencer) are the engine's own: Hold latches the pattern, not its notes
    void releaseKey(int key)
    {
        const bool hold = holdOn() && key < 1000;
        if (s_.voiceMode != 0)
        {
            for (int i = 0; i < monoN_; ++i) if (monoStack_[i] == key) { std::copy(monoStack_ + i + 1, monoStack_ + monoN_, monoStack_ + i); --monoN_; break; }
            if (monoN_ > 0 && !hold)
            {
                const int back = monoStack_[monoN_ - 1];
                const int note = std::clamp(back + s_.transpose, 0, 127);
                if (s_.voiceMode == 1) for (auto& v : voices_) { v.key = back; v.target = (float)note; v.note = note; }
                else { voices_[0].key = back; voices_[0].target = (float)note; voices_[0].note = note; }
                lastPitch_ = (float)note;
                return;
            }
        }
        for (auto& v : voices_)
            if (v.key == key && v.gate)
            {
                if (hold) { v.sustained = true; continue; }
                v.gate = false; v.gateOffEnvs();
            }
    }
    void releaseSustained()
    {
        for (auto& v : voices_)
            if (v.sustained) { v.sustained = false; v.gate = false; v.gateOffEnvs(); }
        if (s_.voiceMode != 0) monoN_ = 0;
    }

    // ---- arpeggiator ----
    int held_[kMaxHeld] = {};
    bool heldDown_[kMaxHeld] = {};
    int heldN_ = 0;
    int arpIdx_ = -1, arpDir_ = 1, arpNote_ = -1, arpGateLeft_ = 0;
    Rng arpRng_;

    void arpKeyDown(int key)
    {
        // a fresh chord (nothing down) starts the pattern again; with Hold it replaces the latched one
        bool any = false; for (int i = 0; i < heldN_; ++i) any |= heldDown_[i];
        if (!any) { heldN_ = 0; arpIdx_ = -1; arpDir_ = 1; startNow_ = true; }
        for (int i = 0; i < heldN_; ++i) if (held_[i] == key) { heldDown_[i] = true; return; }
        if (heldN_ < kMaxHeld) { held_[heldN_] = key; heldDown_[heldN_] = true; ++heldN_; }
    }
    void arpKeyUp(int key)
    {
        for (int i = 0; i < heldN_; ++i) if (held_[i] == key) heldDown_[i] = false;
        if (!holdOn()) arpPrune();
    }
    void arpPrune()
    {
        int w = 0;
        for (int i = 0; i < heldN_; ++i) if (heldDown_[i]) { held_[w] = held_[i]; heldDown_[w] = true; ++w; }
        heldN_ = w;
        if (heldN_ == 0 && arpNote_ >= 0) { releaseKey(1000); arpNote_ = -1; }
    }
    int arpNext()
    {
        if (heldN_ == 0) return -1;
        int sorted[kMaxHeld];
        std::copy(held_, held_ + heldN_, sorted);
        if (s_.arp != 5) std::sort(sorted, sorted + heldN_);
        const int oct = std::clamp(s_.arpOct, 1, 4);
        const int total = heldN_ * oct;
        auto at = [&](int i) { return sorted[i % heldN_] + 12 * (i / heldN_); };
        switch (s_.arp)
        {
            case 1: case 5: arpIdx_ = (arpIdx_ + 1) % total; return at(arpIdx_);
            case 2: arpIdx_ = (arpIdx_ <= 0 || arpIdx_ > total) ? total - 1 : arpIdx_ - 1; return at(arpIdx_);
            case 3:
            {
                if (total == 1) { arpIdx_ = 0; return at(0); }
                int next = arpIdx_ + arpDir_;
                if (next >= total) { arpDir_ = -1; next = total - 2; }
                if (next < 0) { arpDir_ = 1; next = 1; }
                arpIdx_ = next; return at(arpIdx_);
            }
            case 4: arpIdx_ = (int)(arpRng_.nextU() % (uint32_t)total); return at(arpIdx_);
        }
        return -1;
    }

    // ---- sequencer ----
    Pattern pattern_;
    int seqPos_ = -1, seqKey_ = -1, seqGateLeft_ = 0;
    int seqNotes_[kStepNotes] = {};
    int seqNotesN_ = 0;
    int64_t sampleNow_ = 0, writeChordAt_ = -1000000;

    void writeSeqNote(int key)
    {
        // notes struck within 40 ms of each other are one chord (one step)
        const bool sameChord = sampleNow_ - writeChordAt_ < (int64_t)(0.040f * fs_) && pattern_.len > 0;
        if (sameChord)
        {
            Step& st = pattern_.steps[pattern_.len - 1];
            if (!st.tie && st.n < kStepNotes) { st.notes[st.n++] = (uint8_t)key; ++patternVersion_; }
            return;
        }
        if (pattern_.len >= kMaxSteps) return;
        Step st; st.n = 1; st.notes[0] = (uint8_t)key;
        pattern_.steps[pattern_.len++] = st;
        writeChordAt_ = sampleNow_;
        ++patternVersion_;
    }
    void seqKeyDown(int key)
    {
        seqKey_ = key;
        seqPos_ = -1;
        startNow_ = true;
    }
    void seqKeyUp(int key)
    {
        if (key != seqKey_ || holdOn()) return;
        seqKey_ = -1; seqPos_ = -1;
        seqRelease();
    }
    void seqRelease()
    {
        for (int i = 0; i < seqNotesN_; ++i) releaseKey(2000 + i);
        seqNotesN_ = 0;
    }
    void seqStep()
    {
        if (seqKey_ < 0 || pattern_.len == 0) return;
        seqPos_ = (seqPos_ + 1) % pattern_.len;
        const Step& st = pattern_.steps[seqPos_];
        if (st.tie) { seqGateLeft_ = stepSamples(); return; }        // keep sounding
        seqRelease();
        const int shift = seqKey_ - 60;                                 // middle C plays the pattern as written
        for (int i = 0; i < st.n && i < kStepNotes; ++i)
        {
            const int note = std::clamp((int)st.notes[i] + shift, 0, 127);
            startNote(2000 + i, note, 0.85f);
            seqNotes_[i] = note;
        }
        seqNotesN_ = st.n;
        seqGateLeft_ = std::max(1, (int)(stepSamples() * clampf(s_.seqGate / 127.0f, 0.05f, 1.0f)));
    }

    // ---- shared clock for arp and sequencer ----
    int64_t stepClock_ = 0;
    double stepPhase_ = -1.0;    // last transport step index (synced), -1 = free-running
    bool playing_ = false, startNow_ = false;
    double ppq_ = 0.0, bpm_ = 120.0;

    int rateIndex() const { return (s_.seqMode == 2 && pattern_.len > 0) ? s_.seqRate : s_.arpRate; }
    int stepSamples() const
    {
        const double qn = kRateQN[std::clamp(rateIndex(), 0, 6)];
        return std::max(1, (int)(qn * 60.0 / bpm_ * fs_));
    }
    bool clockUsers() const { return (s_.seqMode == 2 && pattern_.len > 0 && seqKey_ >= 0) || (s_.arp != 0 && heldN_ > 0); }

    void fireStep()
    {
        if (s_.seqMode == 2 && pattern_.len > 0) { seqStep(); return; }
        if (s_.arp == 0) return;
        if (arpNote_ >= 0) { releaseKey(1000); arpNote_ = -1; }
        const int n = arpNext();
        if (n < 0) return;
        startNote(1000, n, 0.85f);
        arpNote_ = n;
        arpGateLeft_ = std::max(1, (int)(stepSamples() * clampf(s_.arpGate / 127.0f, 0.05f, 1.0f)));
    }

    void clockTick(int m)
    {
        sampleNow_ += m;
        // gate ends inside the block granularity (kCtl samples)
        if (arpNote_ >= 0 && arpGateLeft_ > 0) { arpGateLeft_ -= m; if (arpGateLeft_ <= 0 && s_.arpGate < 127) { releaseKey(1000); arpNote_ = -1; } }
        if (seqNotesN_ > 0 && seqGateLeft_ > 0)
        {
            seqGateLeft_ -= m;
            const bool nextTie = pattern_.len > 0 && pattern_.steps[(seqPos_ + 1) % pattern_.len].tie;
            if (seqGateLeft_ <= 0 && !nextTie) seqRelease();
        }
        const double qn = kRateQN[std::clamp(rateIndex(), 0, 6)];
        if (!clockUsers()) { stepPhase_ = -1.0; stepClock_ = 0; startNow_ = false; if (playing_) ppq_ += (double)m * bpm_ / 60.0 / fs_; return; }
        if (startNow_)
        {
            // the first step plays at once, then the steps follow the grid
            startNow_ = false;
            fireStep();
            stepPhase_ = std::floor(ppq_ / qn);
            stepClock_ = stepSamples();
        }
        else if (playing_)
        {
            // locked to the MPC's bar grid
            const double idx = std::floor(ppq_ / qn);
            if (idx != stepPhase_) { stepPhase_ = idx; fireStep(); }
        }
        else
        {
            if (stepClock_ <= 0) { fireStep(); stepClock_ += stepSamples(); }
        }
        stepClock_ -= m;
        if (playing_) ppq_ += (double)m * bpm_ / 60.0 / fs_;
    }

    // ---- per-block and control-rate maths ----
    float fs_ = 44100.0f;
    Settings s_;
    Voice voices_[kVoices];
    Chorus chorus_;
    float mono_[4096] = {};
    uint32_t ageCounter_ = 0;
    float lastPitch_ = -1.0f;
    float bend_ = 0.0f, wheel_ = 0.0f, press_ = 0.0f, expr_ = 0.0f, breath_ = 0.0f, lastVel_ = 0.8f;
    bool pedal_ = false;
    float lfoPh_ = 0, lfoOut_ = 0, lfoHeld_ = 0;
    Rng lfoRng_, noiseRng_, phaseRng_;
    float dcBlock_ = 0, dcPrev_ = 0;
    float condLp_ = 0, hissAct_ = 0, tiltLp_ = 0, tiltA_ = 0.2f;   // output stage (0.4.0)
    Rng hissRng_, cmRng_;
    float hpA_ = 0.0f;
    int hpFor_ = -1;
    float glideCoef_ = 1.0f;

    void hpCoefFor(int pos)
    {
        static const float hz[4] = { 12.0f, 180.0f, 420.0f, 1000.0f };
        hpFor_ = pos;
        hpA_ = std::exp(-2.0f * 3.14159265f * hz[std::clamp(pos, 0, 3)] / fs_);
    }

    void updateStatic()
    {
        if (s_.hpf != hpFor_) hpCoefFor(s_.hpf);
        const float a = envTimeMs(s_.attack, 1.0f, 12.0f);   // 1 ms .. 4 s
        const float d = envTimeMs(s_.decay, 3.0f, 11.7f);    // 3 ms .. 10 s
        const float r = envTimeMs(s_.release, 3.0f, 11.7f);
        const float sus = s_.sustain / 127.0f;
        const float a2 = envTimeMs(s_.e2Attack, 1.0f, 12.0f);
        const float d2 = envTimeMs(s_.e2Decay, 3.0f, 11.7f);
        const float r2 = envTimeMs(s_.e2Release, 3.0f, 11.7f);
        const float sus2 = s_.e2Sustain / 127.0f;
        const bool env2Amp = s_.vcaEnv == 1 && s_.vcaMode == 0;
        for (auto& v : voices_)
        {
            const float t = 1.0f + 0.12f * (s_.drift / 127.0f) * v.driftTime;
            v.env.set(fs_, a * t, d * t, sus, r * t);
            v.env2.set(fs_, a2 * t, d2 * t, sus2, r2 * t);
            // switching the VCA's envelope only takes effect for sounding voices whose new envelope is running
            if (v.useEnv2 != env2Amp && (env2Amp ? v.env2.stage : v.env.stage) != Adsr::Idle) v.useEnv2 = env2Amp;
            else if (!v.active()) v.useEnv2 = env2Amp;
        }
        const float gMs = s_.glide <= 0 ? 0.0f : envTimeMs(s_.glide, 4.0f, 9.0f);   // 4 ms .. 2 s
        glideCoef_ = gMs <= 0 ? 1.0f : 1.0f - std::exp(-(float)kCtl / (gMs * 0.001f * fs_ / 3.0f));
    }

    // ASSIGN: the value (0..1) of a performance source for one voice
    float asgSource(int src, const Voice& v) const
    {
        switch (src)
        {
            case 1: return wheel_;
            case 2: return press_;
            case 3: return v.vel;
            case 4: return expr_;
            case 5: return breath_;
            default: return 0.0f;
        }
    }
    // the summed ASSIGN amount (-1..1 per slot) reaching destination dst for this voice
    float asg(int dst, const Voice& v) const
    {
        float m = 0.0f;
        for (int k = 0; k < 2; ++k)
            if (s_.asgSrc[k] != 0 && s_.asgDst[k] == dst)
                m += asgSource(s_.asgSrc[k], v) * clampf((s_.asgAmt[k] - 64.0f) / 63.0f, -1.0f, 1.0f);
        return m;
    }

    static float lfoShape(int wave, float ph, float held)
    {
        switch (wave)
        {
            case 0: return std::sin(ph * 6.2831853f);
            case 1: return ph < 0.5f ? 1.0f : -1.0f;
            default: return held;
        }
    }

    void controlTick(int m)
    {
        // the one LFO (ASSIGN LFO Rate follows the last velocity when velocity is its source)
        Voice proxy; proxy.vel = lastVel_;
        const float rateOct = asg(9, proxy) * 3.0f;
        const float hz = 0.06f * std::exp2(s_.lfoRate / 127.0f * 8.6f + rateOct);   // 0.06 .. 23 Hz
        lfoPh_ += hz * (float)m / fs_;
        bool wrapped = false;
        while (lfoPh_ >= 1.0f) { lfoPh_ -= 1.0f; wrapped = true; }
        if (wrapped) lfoHeld_ = lfoRng_.next();
        lfoOut_ = lfoShape(s_.lfoWave, lfoPh_, lfoHeld_);
        const bool keySync = s_.lfoSync == 1;
        const float dt = (float)m / fs_;
        const float delayS = (s_.lfoDelay / 127.0f) * (s_.lfoDelay / 127.0f) * 4.0f;

        const float bendSemis = (s_.bendRange == 0 ? 2.0f : (s_.bendRange == 1 ? 4.0f : 7.0f)) * bend_;
        const float dcoLfo = (s_.dcoLfo / 127.0f) * (s_.dcoLfo / 127.0f) * 7.0f;           // up to +/- 7 semitones
        const float wheelVib = wheel_ * (s_.modWheelDepth / 127.0f) * 0.8f;               // up to +/- 0.8 semitone
        const float dcoEnv = (s_.dcoEnv / 127.0f) * (s_.dcoEnv / 127.0f) * 36.0f * (s_.dcoEnvPol ? -1.0f : 1.0f);
        const float fine = (s_.d2Fine - 64.0f) / 63.0f * 0.5f;                            // +/- 50 cents
        static const float rangeSemi[3] = { -12.0f, 0.0f, 12.0f };
        const float r1 = rangeSemi[std::clamp(s_.d1Range, 0, 2)];
        const float r2 = rangeSemi[std::clamp(s_.d2Range, 0, 2)] + (float)s_.d2Tune + fine;
        // the programmer's four switches; DCO MOD TO "DCO-2" (0.1/0.2 patches) still turns DCO-1's off
        const bool both = s_.dcoModTo == 0;
        const bool l1 = s_.d1Lfo && both, e1 = s_.d1Env && both, l2 = s_.d2Lfo, e2 = s_.d2Env;
        const float driftAmt = s_.drift / 127.0f;
        const float cutOct = s_.cutoff / 127.0f * 10.2f;                                   // 16 Hz .. 19 kHz
        const float envOct0 = (s_.vcfEnv / 127.0f) * 9.0f * (s_.vcfEnvPol ? -1.0f : 1.0f);
        const float lfoOct0 = (s_.vcfLfo / 127.0f) * (s_.vcfLfo / 127.0f) * 4.0f;
        const float kf = s_.keyFollow / 127.0f * 1.1f;
        const bool velVcf = s_.velDest != 2;
        const float velOct = velVcf ? s_.velocity / 127.0f * 2.5f : 0.0f;
        const float nyq = 0.45f * fs_;
        const float pwBase1 = 0.5f - (s_.d1Pw / 127.0f) * 0.45f, pwBase2 = 0.5f - (s_.d2Pw / 127.0f) * 0.45f;
        const float pwmAmt = (s_.pwm / 127.0f) * 0.42f;
        const bool anyAsg = s_.asgSrc[0] != 0 || s_.asgSrc[1] != 0;
        const float cmAmt = s_.circuitMod / 127.0f;                                         // up to +/-16 cents, +/-0.35 oct
        const float cmGlide = 1.0f - std::exp(-dt / 0.12f);

        for (auto& v : voices_)
        {
            if (!v.active()) continue;
            v.lfoClock += dt;
            if (delayS <= 0.0f) v.lfoFade = 1.0f;
            else v.lfoFade = clampf((v.lfoClock - 0.5f * delayS) / (0.5f * delayS), 0.0f, 1.0f);
            float raw = lfoOut_;
            if (keySync)
            {
                v.lfoPh += hz * dt;
                bool w = false;
                while (v.lfoPh >= 1.0f) { v.lfoPh -= 1.0f; w = true; }
                if (w) v.lfoHeld = lfoRng_.next();
                raw = lfoShape(s_.lfoWave, v.lfoPh, v.lfoHeld);
            }
            const float lfo = raw * v.lfoFade;
            // ASSIGN, per voice (velocity differs per voice)
            float aCut = 0, aRes = 0, aEnv = 0, aVlfo = 0, aVib = 0, aP2 = 0, aMix = 0, aPwm = 0, aLvl = 0;
            if (anyAsg)
            {
                aCut = asg(0, v); aRes = asg(1, v); aEnv = asg(2, v); aVlfo = asg(3, v); aVib = asg(4, v);
                aP2 = asg(5, v); aMix = asg(6, v); aPwm = asg(7, v); aLvl = asg(8, v);
            }
            v.pitch += (v.target + v.detune - v.pitch) * glideCoef_;
            // Circuit Mod: a fresh random target every 0.15-0.6 s, glided to, so each voice wanders on its own
            v.cmClock -= dt;
            if (v.cmClock <= 0.0f)
            {
                v.cmPT = cmRng_.next(); v.cmCT = cmRng_.next();
                v.cmClock = 0.375f + 0.225f * cmRng_.next();
            }
            v.cmP += (v.cmPT - v.cmP) * cmGlide; v.cmC += (v.cmCT - v.cmC) * cmGlide;
            const float e = v.env.out;
            const float base = v.pitch + bendSemis + wheelVib * raw + aVib * raw + v.driftPitch * driftAmt * 0.04f
                               + v.cmP * cmAmt * 0.16f;
            const float lfoP = dcoLfo * lfo, envP = dcoEnv * e;
            const float p1 = base + r1 + (l1 ? lfoP : 0.0f) + (e1 ? envP : 0.0f);
            const float p2 = base + r2 + (l2 ? lfoP : 0.0f) + (e2 ? envP : 0.0f) + aP2 * 12.0f;
            v.inc1 = std::min(0.45f, 8.1757989f * std::exp2(p1 / 12.0f) / fs_);
            v.inc2 = std::min(0.45f, 8.1757989f * std::exp2(p2 / 12.0f) / fs_);
            // pulse width: the knob, then PWM from the LFO (bipolar) or an envelope, then ASSIGN
            const float pm = s_.pwmSrc == 0 ? lfo : (s_.pwmSrc == 1 ? e : v.env2.out);
            const float dpw = pwmAmt * pm + aPwm * 0.4f;
            v.pw1 = clampf((s_.d1Wave == 2 ? 0.5f : pwBase1) - dpw, 0.04f, 0.96f);
            v.pw2 = clampf((s_.d2Wave == 2 ? 0.5f : pwBase2) - dpw, 0.04f, 0.96f);
            v.mixMod = aMix * 0.5f;
            v.lvlMod = clampf(1.0f + aLvl, 0.0f, 2.0f);
            const float velAmt = velOct * (v.vel - 0.75f);
            const float envOct = envOct0 * clampf(1.0f + aEnv, 0.0f, 2.0f);
            const float lfoOct = lfoOct0 + aVlfo * 3.0f;
            const float oct = cutOct + envOct * e + lfoOct * lfo + kf * (v.pitch - 60.0f) / 12.0f + velAmt
                              + v.driftCut * driftAmt * 0.25f + v.cmC * cmAmt * 0.35f + aCut * 5.0f;
            float fc = 16.0f * std::exp2(oct);
            fc = clampf(fc, 10.0f, nyq);
            const float g = std::tan(3.14159265f * fc / fs_);
            v.G = g / (1.0f + g);
            const float res = clampf(s_.reso / 127.0f + aRes * 0.5f, 0.0f, 1.0f);
            v.k = res * 4.15f;                                                            // self-oscillates at the top
            v.gComp = 1.0f + 0.55f * res;
        }
    }

    void renderVoice(Voice& v, float* out, int m)
    {
        const int w1 = s_.d1Wave, w2 = s_.d2Wave, xm = s_.xmod;
        const float mix = clampf(s_.mix / 127.0f + v.mixMod, 0.0f, 1.0f);
        const float g1 = std::cos(mix * 1.5707963f), g2 = std::sin(mix * 1.5707963f);
        const float lvl = (s_.vcaLevel / 127.0f) * (s_.vcaLevel / 127.0f) * 2.2f * v.lvlMod;
        const float velGain = s_.velDest == 1 ? 1.0f : 1.0f - (s_.velocity / 127.0f) * (1.0f - v.vel) * 0.85f;
        const bool gateMode = s_.vcaMode == 1;
        const float gA = 1.0f - std::exp(-1.0f / (0.003f * fs_));
        const float G = v.G, k = v.k, beta = 1.0f - G;
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float pw1 = v.pw1, pw2 = v.pw2;
        for (int i = 0; i < m; ++i)
        {
            // ---- DCO-1 (master) ----
            const float dt1 = v.inc1, dt2 = v.inc2;
            v.ph1 += dt1;
            bool reset = false;
            float resetFrac = 0.0f;
            if (v.ph1 >= 1.0f) { v.ph1 -= 1.0f; reset = true; resetFrac = v.ph1 / dt1; }
            float o1 = osc(w1, v.ph1, dt1, pw1);
            // ---- DCO-2 ----
            float o2;
            if (w2 == 3)
            {
                v.noiseLp += (noiseRng_.next() - v.noiseLp) * 0.6f;
                o2 = v.noiseLp * 1.4f;
            }
            else
            {
                v.ph2 += dt2;
                if (v.ph2 >= 1.0f) v.ph2 -= 1.0f;
                if (xm == 1 && reset)
                {
                    // hard sync: DCO-2 restarts with DCO-1; half a BLEP smooths the jump
                    const float before = naive(w2, v.ph2, pw2);
                    v.ph2 = resetFrac * dt2;
                    const float after = naive(w2, v.ph2, pw2);
                    o2 = after + 0.5f * (after - before) * polyBlep(v.ph2, dt2);
                }
                else o2 = osc(w2, v.ph2, dt2, pw2);
            }
            // metal: DCO-2's output modulates DCO-1 (the owner's manual: "by controlling the DCO-1 with the output
            // signal from the DCO-2"). Amplitude modulation, so DCO-1's own pitch stays audible beside the
            // ring-type sum and difference tones; the mix knob still sets DCO-1 (metal) against DCO-2 (plain).
            if (xm == 2) o1 = (o1 + o1 * o2) * 0.62f;
            const float src = o1 * g1 + o2 * g2;
            // ---- VCF: 4-pole OTA cascade with saturating feedback (zero-delay solved, then the tanh) ----
            const float S = G3 * beta * v.s[0] + G2 * beta * v.s[1] + G * beta * v.s[2] + beta * v.s[3];
            const float yEst = (G4 * src * v.gComp + S) / (1.0f + k * G4);
            const float x = fastTanh(src * v.gComp - k * yEst);
            float y = x;
            for (int st = 0; st < 4; ++st)
            {
                const float vv = (y - v.s[st]) * G;
                const float lp = vv + v.s[st];
                v.s[st] = lp + vv;
                y = lp;
            }
            // ---- HPF (four fixed steps) ----
            const float hp = y - v.hpState;
            v.hpState = y + hpA_ * (v.hpState - y);
            // ---- VCA ----
            const float e = v.env.tick();
            const float e2 = v.env2.tick();
            float amp;
            if (gateMode)
            {
                v.gateEnv += ((v.gate ? 1.0f : 0.0f) - v.gateEnv) * gA;
                amp = v.gateEnv;
                if (!v.gate && v.gateEnv < 1e-5f) { v.gateEnv = 0.0f; v.killEnvs(); }
            }
            else
            {
                amp = v.useEnv2 ? e2 : e;
                v.gateEnv = 0.0f;
            }
            out[i] += hp * amp * lvl * velGain;
        }
    }

    // the same re-centred waveforms as osc(), without the BLEP (the sync path adds its own). 0.3.0 left the pulse's
    // centring out here, so every sync reset put a one-sample spike of (2 * width - 1) into DCO-2's pulse and square.
    static float naive(int w, float ph, float pw)
    {
        if (w == 0) return 2.0f * ph - 1.0f;
        return (ph < pw ? 1.0f : -1.0f) - (2.0f * pw - 1.0f);
    }
    static float osc(int w, float ph, float dt, float pw)
    {
        if (w == 0) return 2.0f * ph - 1.0f - polyBlep(ph, dt);
        float y = ph < pw ? 1.0f : -1.0f;
        y += polyBlep(ph, dt);
        float t2 = ph - pw; if (t2 < 0.0f) t2 += 1.0f;
        y -= polyBlep(t2, dt);
        return y - (2.0f * pw - 1.0f);   // re-centred: no DC at any width (0.2.0 added it instead: fixed in 0.3.0)
    }
};

}  // namespace jcz

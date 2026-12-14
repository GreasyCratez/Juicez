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
//          sync or metal from DCO-1, tune, fine)                                                              VCA (ENV or GATE)
//   pitch: key + range + bend + LFO + ENV (+/-), to both DCOs or DCO-2 only                                    |
//                                                                                     6 voices summed -> CHORUS -> L / R
//
// One LFO (sine / square / random) is shared by all voices; each voice fades it in after the LFO DELAY time from its
// own key-on. One ADSR per voice drives the DCO pitch, the VCF and (in ENV mode) the VCA, as on the original.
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
};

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
    Adsr env;

    bool active() const { return env.stage != Adsr::Idle || gateEnv > 1e-5f; }
    void reset()
    {
        note = key = -1; gate = sustained = false;
        ph1 = ph2 = 0; s[0] = s[1] = s[2] = s[3] = 0; hpState = 0; gateEnv = 0; env.kill(); noiseLp = 0;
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
        if (s_.seqMode == 1) { writeSeqNote(key); }
        if (s_.seqMode == 2 && pattern_.len > 0) { seqKeyDown(key); return; }
        if (s_.arp != 0) { arpKeyDown(key); return; }
        startNote(key, key, vel / 127.0f);
    }
    void noteOff(int key)
    {
        if (s_.seqMode == 2 && pattern_.len > 0) { seqKeyUp(key); return; }
        if (s_.arp != 0) { arpKeyUp(key); return; }
        releaseKey(key);
    }
    void pitchBend(int v) { bend_ = clampf((float)v / 8192.0f, -1.0f, 1.0f); }
    void modWheel(int v) { wheel_ = (float)v / 127.0f; }
    void holdPedal(bool on) { pedal_ = on; if (!holdOn()) releaseSustained(); }
    void allNotesOff()
    {
        for (auto& v : voices_) { v.gate = false; v.sustained = false; v.env.gateOff(); }
        heldN_ = 0; arpNote_ = -1; seqKey_ = -1; seqPos_ = -1; seqNotesN_ = 0;
    }
    // called by the plugin when the Hold switch changes (the pedal and the switch are or'ed)
    void holdChanged() { if (!holdOn()) { releaseSustained(); if (s_.arp != 0) arpPrune(); } }

    // sequencer editing (Write mode)
    void clearPattern() { pattern_.len = 0; writeChordAt_ = -1000000; }
    void writeRest() { if (pattern_.len < kMaxSteps) { pattern_.steps[pattern_.len] = Step(); ++pattern_.len; } writeChordAt_ = -1000000; }
    void writeTie()
    {
        if (pattern_.len < kMaxSteps && pattern_.len > 0) { Step st; st.tie = true; pattern_.steps[pattern_.len++] = st; }
        writeChordAt_ = -1000000;
    }
    const Pattern& pattern() const { return pattern_; }
    void setPattern(const Pattern& p) { pattern_ = p; pattern_.len = std::clamp(pattern_.len, 0, kMaxSteps); }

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

    void seedDrift(Voice& v, int i)
    {
        Rng r; r.s = 0x9E3779B9u * (uint32_t)(i + 1) + 77u;
        v.driftPitch = r.next(); v.driftCut = r.next(); v.driftTime = r.next();
    }

    // ---- voice assignment ----
    Voice* findVoice(int key)
    {
        // a voice already on this key is reused (same as pressing it again on the original)
        for (auto& v : voices_) if (v.key == key && v.active()) return &v;
        Voice* best = nullptr;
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
        if (!legato) { v.lfoClock = 0.0f; v.lfoFade = s_.lfoDelay > 0 ? 0.0f : 1.0f; }
        if (!wasActive) { v.ph1 = 0.0f; v.ph2 = 0.0f; }   // DCOs restart in phase, as digitally reset oscillators do
        v.env.gateOn(legato);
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
            for (int i = 1; i < kVoices; ++i) if (voices_[i].active()) voices_[i].env.gateOff();
            pushMono(key);
            return;
        }
        Voice* v = findVoice(key);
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
                v.gate = false; v.env.gateOff();
            }
    }
    void releaseSustained()
    {
        for (auto& v : voices_)
            if (v.sustained) { v.sustained = false; v.gate = false; v.env.gateOff(); }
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
            if (!st.tie && st.n < kStepNotes) st.notes[st.n++] = (uint8_t)key;
            return;
        }
        if (pattern_.len >= kMaxSteps) return;
        Step st; st.n = 1; st.notes[0] = (uint8_t)key;
        pattern_.steps[pattern_.len++] = st;
        writeChordAt_ = sampleNow_;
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
        seqGateLeft_ = (int)(stepSamples() * 0.92f);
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
    float bend_ = 0.0f, wheel_ = 0.0f;
    bool pedal_ = false;
    float lfoPh_ = 0, lfoOut_ = 0, lfoHeld_ = 0;
    Rng lfoRng_, noiseRng_;
    float dcBlock_ = 0, dcPrev_ = 0;
    float hpA_ = 0.0f;
    int hpFor_ = -1;
    float glideCoef_ = 1.0f;
    float pw_[3] = { 0.5f, 0.27f, 0.5f };   // Saw (unused), Pulse (narrow), Square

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
        for (auto& v : voices_)
        {
            const float t = 1.0f + 0.12f * (s_.drift / 127.0f) * v.driftTime;
            v.env.set(fs_, a * t, d * t, sus, r * t);
        }
        const float gMs = s_.glide <= 0 ? 0.0f : envTimeMs(s_.glide, 4.0f, 9.0f);   // 4 ms .. 2 s
        glideCoef_ = gMs <= 0 ? 1.0f : 1.0f - std::exp(-(float)kCtl / (gMs * 0.001f * fs_ / 3.0f));
    }

    void controlTick(int m)
    {
        // the one LFO
        const float hz = 0.06f * std::exp2(s_.lfoRate / 127.0f * 8.6f);          // 0.06 .. 23 Hz
        lfoPh_ += hz * (float)m / fs_;
        bool wrapped = false;
        while (lfoPh_ >= 1.0f) { lfoPh_ -= 1.0f; wrapped = true; }
        if (wrapped) lfoHeld_ = lfoRng_.next();
        switch (s_.lfoWave)
        {
            case 0: lfoOut_ = std::sin(lfoPh_ * 6.2831853f); break;
            case 1: lfoOut_ = lfoPh_ < 0.5f ? 1.0f : -1.0f; break;
            default: lfoOut_ = lfoHeld_; break;
        }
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
        const float driftAmt = s_.drift / 127.0f;
        const float cutOct = s_.cutoff / 127.0f * 10.2f;                                   // 16 Hz .. 19 kHz
        const float envOct = (s_.vcfEnv / 127.0f) * 9.0f * (s_.vcfEnvPol ? -1.0f : 1.0f);
        const float lfoOct = (s_.vcfLfo / 127.0f) * (s_.vcfLfo / 127.0f) * 4.0f;
        const float kf = s_.keyFollow / 127.0f * 1.1f;
        const float velOct = s_.velocity / 127.0f * 2.5f;
        const float res = s_.reso / 127.0f;
        const float k = res * 4.15f;                                                      // self-oscillates at the top
        const float nyq = 0.45f * fs_;

        for (auto& v : voices_)
        {
            if (!v.active()) continue;
            v.lfoClock += dt;
            if (delayS <= 0.0f) v.lfoFade = 1.0f;
            else v.lfoFade = clampf((v.lfoClock - 0.5f * delayS) / (0.5f * delayS), 0.0f, 1.0f);
            const float lfo = lfoOut_ * v.lfoFade;
            v.pitch += (v.target + v.detune - v.pitch) * glideCoef_;
            const float e = v.env.out;
            const float base = v.pitch + bendSemis + (dcoLfo * lfo) + wheelVib * lfoOut_ + v.driftPitch * driftAmt * 0.04f;
            const float envP = dcoEnv * e;
            const float p1 = base + r1 + (s_.dcoModTo == 0 ? envP : 0.0f) - (s_.dcoModTo == 1 ? dcoLfo * lfo : 0.0f);
            const float p2 = base + r2 + envP;
            v.inc1 = std::min(0.45f, 8.1757989f * std::exp2(p1 / 12.0f) / fs_);
            v.inc2 = std::min(0.45f, 8.1757989f * std::exp2(p2 / 12.0f) / fs_);
            const float velAmt = velOct * (v.vel - 0.75f);
            const float oct = cutOct + envOct * e + lfoOct * lfo + kf * (v.pitch - 60.0f) / 12.0f + velAmt
                              + v.driftCut * driftAmt * 0.25f;
            float fc = 16.0f * std::exp2(oct);
            fc = clampf(fc, 10.0f, nyq);
            const float g = std::tan(3.14159265f * fc / fs_);
            v.G = g / (1.0f + g);
            v.k = k;
            v.gComp = 1.0f + 0.55f * res;
        }
    }

    void renderVoice(Voice& v, float* out, int m)
    {
        const int w1 = s_.d1Wave, w2 = s_.d2Wave, xm = s_.xmod;
        const float mix = s_.mix / 127.0f;
        const float g1 = std::cos(mix * 1.5707963f), g2 = std::sin(mix * 1.5707963f);
        const float lvl = (s_.vcaLevel / 127.0f) * (s_.vcaLevel / 127.0f) * 2.2f;
        const float velGain = 1.0f - (s_.velocity / 127.0f) * (1.0f - v.vel) * 0.85f;
        const bool gateMode = s_.vcaMode == 1;
        const float gA = 1.0f - std::exp(-1.0f / (0.003f * fs_));
        const float G = v.G, k = v.k, beta = 1.0f - G;
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        for (int i = 0; i < m; ++i)
        {
            // ---- DCO-1 (master) ----
            const float dt1 = v.inc1, dt2 = v.inc2;
            v.ph1 += dt1;
            bool reset = false;
            float resetFrac = 0.0f;
            if (v.ph1 >= 1.0f) { v.ph1 -= 1.0f; reset = true; resetFrac = v.ph1 / dt1; }
            float o1 = osc(w1, v.ph1, dt1);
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
                    const float before = naive(w2, v.ph2);
                    v.ph2 = resetFrac * dt2;
                    const float after = naive(w2, v.ph2);
                    o2 = after + 0.5f * (after - before) * polyBlep(v.ph2, dt2);
                }
                else o2 = osc(w2, v.ph2, dt2);
                if (xm == 2) o2 = o2 * o1 * 1.25f;          // metal: DCO-2 rides DCO-1 (ring-type products)
            }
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
            float amp;
            if (gateMode)
            {
                v.gateEnv += ((v.gate ? 1.0f : 0.0f) - v.gateEnv) * gA;
                amp = v.gateEnv;
                if (!v.gate && v.gateEnv < 1e-5f) { v.gateEnv = 0.0f; v.env.kill(); }
            }
            else
            {
                amp = e;
                v.gateEnv = 0.0f;
            }
            out[i] += hp * amp * lvl * velGain;
        }
    }

    float naive(int w, float ph) const
    {
        if (w == 0) return 2.0f * ph - 1.0f;
        return ph < pw_[w] ? 1.0f : -1.0f;
    }
    float osc(int w, float ph, float dt) const
    {
        if (w == 0) return 2.0f * ph - 1.0f - polyBlep(ph, dt);
        const float pw = pw_[w];
        float y = ph < pw ? 1.0f : -1.0f;
        y += polyBlep(ph, dt);
        float t2 = ph - pw; if (t2 < 0.0f) t2 += 1.0f;
        y -= polyBlep(t2, dt);
        return w == 1 ? y + (2.0f * pw - 1.0f) : y;      // the narrow pulse is re-centred
    }
};

}  // namespace jcz

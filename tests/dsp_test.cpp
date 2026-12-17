// dsp_test.cpp - Juicez engine tests: pitch, voices, envelopes, filter, sync/metal, hold, arpeggiator, sequencer,
// every program's level, and CPU. Runs without a host: python tools/run_tests.py (or tools/check_linux.sh under ASan).
//
// SPDX-License-Identifier: MIT
#include "juicez_engine.h"
#include "juicez_jx3p.h"
#include "juicez_patchgen.h"
#include "juicez_params.h"
#include "juicez_presets.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace jcz;

static int g_fail = 0, g_pass = 0;
#define CHECK(cond, ...)                                                                    \
    do {                                                                                    \
        if (cond) { ++g_pass; }                                                             \
        else { ++g_fail; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } \
    } while (0)

static constexpr float kFs = 44100.0f;

static Settings fromPreset(const Preset& p)
{
    const std::vector<float> v = presetValues(p);
    return settingsFrom(v.data());
}

struct Buf { std::vector<float> L, R; };
static Buf run(Engine& e, int frames, int block = 128)
{
    Buf b; b.L.resize(frames); b.R.resize(frames);
    for (int p = 0; p < frames; p += block) { const int n = std::min(block, frames - p); e.render(&b.L[p], &b.R[p], n); }
    return b;
}
static float peakOf(const std::vector<float>& x, int from = 0)
{
    float pk = 0; for (size_t i = from; i < x.size(); ++i) pk = std::max(pk, std::fabs(x[i])); return pk;
}
static float rmsOf(const std::vector<float>& x, int from, int to)
{
    double s = 0; for (int i = from; i < to; ++i) s += (double)x[i] * x[i]; return (float)std::sqrt(s / std::max(1, to - from));
}
static bool finite(const std::vector<float>& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static float db(float x) { return 20.0f * std::log10(std::max(1e-9f, x)); }

// Frequency by counting rising zero crossings (with a little hysteresis) over a steady section.
static float freqOf(const std::vector<float>& x, int from, int to)
{
    int first = -1, last = -1, n = 0;
    bool low = true;
    for (int i = from + 1; i < to; ++i)
    {
        if (low && x[i - 1] <= 0.0f && x[i] > 0.0f)
        {
            if (first < 0) first = i;
            last = i;
            ++n;
            low = false;
        }
        else if (!low && x[i] < -0.02f) low = true;
    }
    if (n < 2) return 0.0f;
    return (float)(n - 1) * kFs / (float)(last - first);
}

static Settings plainSaw()
{
    Settings s;
    s.d1Wave = 0; s.mix = 0; s.cutoff = 127; s.reso = 0; s.vcfEnv = 0; s.chorus = false; s.drift = 0; s.hpf = 0;
    s.attack = 0; s.decay = 127; s.sustain = 127; s.release = 10; s.keyFollow = 0;
    return s;
}

static void testPitch()
{
    for (int range = 0; range < 3; ++range)
    {
        Engine e; e.prepare(kFs);
        Settings s = plainSaw(); s.d1Range = range; s.cutoff = 60; s.keyFollow = 127;   // tame the harmonics
        e.set(s);
        e.noteOn(69, 100);
        Buf b = run(e, 44100);
        const float want = 440.0f * (range == 0 ? 0.5f : (range == 1 ? 1.0f : 2.0f));
        const float f = freqOf(b.L, 8000, 44100);
        CHECK(std::fabs(f / want - 1.0f) < 0.01f, "DCO1 range %d: A4 measured %.2f Hz, want %.2f", range, f, want);
    }
    // DCO-2 tune +7 semitones, alone
    Engine e; e.prepare(kFs);
    Settings s = plainSaw(); s.mix = 127; s.d2Tune = 7; s.d2Fine = 64; s.cutoff = 60; s.keyFollow = 127;
    e.set(s); e.noteOn(57, 100);
    Buf b = run(e, 44100);
    const float want = 220.0f * std::pow(2.0f, 7.0f / 12.0f);
    const float f = freqOf(b.L, 8000, 44100);
    CHECK(std::fabs(f / want - 1.0f) < 0.01f, "DCO2 tune +7: %.2f Hz, want %.2f", f, want);
    // transpose
    Engine t; t.prepare(kFs);
    Settings st = plainSaw(); st.transpose = -12; st.cutoff = 60; st.keyFollow = 127; t.set(st); t.noteOn(69, 100);
    Buf tb = run(t, 44100);
    CHECK(std::fabs(freqOf(tb.L, 8000, 44100) / 220.0f - 1.0f) < 0.01f, "transpose -12");
}

static void testVoicesAndRelease()
{
    Engine e; e.prepare(kFs);
    Settings s; s.release = 20; e.set(s);
    for (int n = 0; n < 8; ++n) e.noteOn(48 + n * 2, 100);
    run(e, 4410);
    CHECK(e.activeVoices() == kVoices, "8 notes on six voices: %d active", e.activeVoices());
    for (int n = 0; n < 8; ++n) e.noteOff(48 + n * 2);
    Buf b = run(e, 44100);
    CHECK(e.activeVoices() == 0, "all voices free after release: %d", e.activeVoices());
    CHECK(peakOf(b.L, 40000) < 1e-3f, "silence after the release: %g", peakOf(b.L, 40000));

    // gate mode stops at once
    Engine g; g.prepare(kFs);
    Settings gs; gs.vcaMode = 1; gs.release = 127; g.set(gs);
    g.noteOn(60, 100); run(g, 4410); g.noteOff(60);
    Buf gb = run(g, 8820);
    CHECK(g.activeVoices() == 0, "gate VCA: voice free shortly after key-up");
    CHECK(peakOf(gb.L, 4410) < 2e-3f, "gate VCA: silent 100 ms after key-up (%g)", peakOf(gb.L, 4410));
}

static void testHold()
{
    Engine e; e.prepare(kFs);
    Settings s; s.hold = true; e.set(s);
    e.noteOn(60, 100); e.noteOn(64, 100);
    run(e, 2000);
    e.noteOff(60); e.noteOff(64);
    Buf b = run(e, 22050);
    CHECK(e.activeVoices() == 2, "hold keeps both notes: %d", e.activeVoices());
    CHECK(rmsOf(b.L, 20000, 22050) > 1e-3f, "held notes still sound");
    s.hold = false; e.set(s); e.holdChanged();
    run(e, 44100 * 2);
    CHECK(e.activeVoices() == 0, "hold off releases them: %d", e.activeVoices());
    // the pedal (CC 64) does the same
    Engine p; p.prepare(kFs); p.set(Settings());
    p.holdPedal(true); p.noteOn(62, 100); run(p, 1000); p.noteOff(62); run(p, 44100);
    CHECK(p.activeVoices() == 1, "pedal holds");
    p.holdPedal(false); run(p, 88200);
    CHECK(p.activeVoices() == 0, "pedal up releases");
}

static void testFilter()
{
    // a closed filter is darker: compare high-frequency energy (first difference) at two cutoffs
    auto hf = [](float cutoff) {
        Engine e; e.prepare(kFs);
        Settings s = plainSaw(); s.cutoff = cutoff; e.set(s); e.noteOn(48, 100);
        Buf b = run(e, 22050);
        // brightness = rms of the slope over the rms of the signal (a sine at f gives 2*pi*f/fs)
        double d = 0; for (int i = 5001; i < 22050; ++i) d += (double)(b.L[i] - b.L[i - 1]) * (b.L[i] - b.L[i - 1]);
        return std::sqrt(d / (22050 - 5001)) / rmsOf(b.L, 5000, 22050);
    };
    const double open = hf(127), shut = hf(40);
    CHECK(open > 3.0 * shut, "cutoff darkens the sound (open %.3f, closed %.3f)", open, shut);
    // full resonance rings: a short click keeps ringing near the cutoff
    Engine e; e.prepare(kFs);
    Settings s = plainSaw(); s.reso = 127; s.cutoff = 70; s.sustain = 127; e.set(s);
    e.noteOn(36, 100);
    Buf b = run(e, 44100);
    CHECK(finite(b.L) && peakOf(b.L) < 1.0f, "full resonance stays finite and below clipping (%g)", peakOf(b.L));
    // HPF steps remove the bottom
    auto low = [](int hpf) {
        Engine e2; e2.prepare(kFs);
        Settings s2 = plainSaw(); s2.hpf = hpf; s2.d1Range = 0; s2.cutoff = 50; e2.set(s2); e2.noteOn(36, 100);
        Buf b2 = run(e2, 22050);
        return rmsOf(b2.L, 8000, 22050);
    };
    const float h0 = low(0), h3 = low(3);
    CHECK(h3 < 0.5f * h0, "HPF 3 thins a low note (%.4f vs %.4f)", h3, h0);
}

// 0.4.0 output stage: Brilliance tilts, Condition dulls without a level jump, Circuit Mod wanders; defaults are neutral
static void testOutputStage()
{
    auto go = [](float bri, float cm, float cond, int note = 57) {
        Engine e; e.prepare(kFs);
        Settings s = plainSaw(); s.brilliance = bri; s.circuitMod = cm; s.condition = cond; e.set(s);
        e.noteOn(note, 100); e.noteOn(note + 4, 100); e.noteOn(note + 7, 100);
        return run(e, 44100);
    };
    auto bright = [](const Buf& b) {
        double d = 0; for (int i = 5001; i < 44100; ++i) d += (double)(b.L[i] - b.L[i - 1]) * (b.L[i] - b.L[i - 1]);
        return std::sqrt(d / (44100 - 5001)) / rmsOf(b.L, 5000, 44100);
    };
    const Buf flat = go(64, 0, 0), hi = go(127, 0, 0), lo = go(0, 0, 0), old = go(64, 0, 127), wob = go(64, 127, 0);
    CHECK(finite(hi.L) && finite(lo.L) && finite(old.L) && finite(wob.L), "output stage stays finite");
    CHECK(bright(hi) > 1.5 * bright(flat) && bright(lo) < 0.8 * bright(flat), "Brilliance tilts (lo %.3f flat %.3f hi %.3f)",
          bright(lo), bright(flat), bright(hi));
    CHECK(bright(old) < 0.85 * bright(flat), "Condition dulls the top (%.3f vs %.3f)", bright(old), bright(flat));
    const float dl = db(rmsOf(old.L, 5000, 44100)) - db(rmsOf(flat.L, 5000, 44100));
    CHECK(std::fabs(dl) < 3.0f, "Condition holds the level (%.2f dB)", dl);
    for (float v : { 0.0f, 127.0f })
    {
        const Buf b = v > 0 ? hi : lo;
        const float d = db(rmsOf(b.L, 5000, 44100)) - db(rmsOf(flat.L, 5000, 44100));
        CHECK(std::fabs(d) < 6.0f, "Brilliance %g level %.2f dB", v, d);
    }
    float diff = 0; for (int i = 0; i < 44100; ++i) diff = std::max(diff, std::fabs(wob.L[i] - flat.L[i]));
    CHECK(diff > 0.01f, "Circuit Mod changes the sound (%g)", diff);
    Engine q; q.prepare(kFs); Settings s = plainSaw(); s.condition = 127; q.set(s); run(q, 44100);
    const Buf quiet = run(q, 44100);
    CHECK(peakOf(quiet.L) < 1e-4f, "no hiss with no notes (%g)", peakOf(quiet.L));
    const Settings d = settingsFrom([] { static float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = (float)kDefs[i].def; return v; }());
    CHECK(d.brilliance == 64.0f && d.circuitMod == 0.0f && d.condition == 0.0f, "0.4.0 defaults are neutral");
}

static void testCrossMod()
{
    for (int xm = 1; xm <= 2; ++xm)
    {
        Engine e; e.prepare(kFs);
        Settings s = plainSaw(); s.xmod = xm; s.mix = 127; s.d2Tune = 5; s.dcoEnv = 90; s.dcoModTo = 1; s.decay = 60; s.sustain = 0;
        e.set(s); e.noteOn(60, 100);
        Buf b = run(e, 44100);
        CHECK(finite(b.L) && peakOf(b.L) > 0.01f && peakOf(b.L) < 1.0f, "cross mod %d sounds (peak %g)", xm, peakOf(b.L));
    }
    // sync: DCO-2 tuned up but synced keeps DCO-1's period
    Engine e; e.prepare(kFs);
    Settings s = plainSaw(); s.xmod = 1; s.mix = 127; s.d2Tune = 5; s.cutoff = 50; s.keyFollow = 127; e.set(s); e.noteOn(57, 100);
    Buf b = run(e, 44100);
    const float f = freqOf(b.L, 8000, 44100);
    CHECK(std::fabs(f / 220.0f - 1.0f) < 0.02f, "sync locks DCO-2 to DCO-1's pitch: %.2f Hz", f);
}

static void testUnisonSolo()
{
    Engine e; e.prepare(kFs);
    Settings s; s.voiceMode = 1; e.set(s);
    e.noteOn(60, 100); run(e, 2000);
    CHECK(e.activeVoices() == kVoices, "unison stacks six voices: %d", e.activeVoices());
    e.noteOn(64, 100); run(e, 2000);
    CHECK(e.voice(0).note == 64 && e.voice(5).note == 64, "unison follows the last note");
    e.noteOff(64); run(e, 2000);
    CHECK(e.voice(0).note == 60, "unison falls back to the held note");
    Engine m; m.prepare(kFs);
    Settings ms; ms.voiceMode = 2; m.set(ms);
    m.noteOn(60, 100); m.noteOn(67, 100); run(m, 4000);
    CHECK(m.activeVoices() == 1, "solo uses one voice: %d", m.activeVoices());
}

static int countOnsets(const Buf& b, int from)
{
    // onsets = envelope rising through a threshold, on a smoothed rectified signal
    int n = 0; float env = 0; bool up = false;
    for (size_t i = from; i < b.L.size(); ++i)
    {
        env += (std::fabs(b.L[i]) - env) * 0.01f;
        if (!up && env > 0.05f) { ++n; up = true; }
        else if (up && env < 0.015f) up = false;
    }
    return n;
}

static void testArp()
{
    Engine e; e.prepare(kFs);
    Settings s = plainSaw(); s.arp = 1; s.arpRate = 3; s.arpGate = 50; s.release = 0; s.attack = 0; s.sustain = 127; s.cutoff = 100;
    e.set(s); e.setTransport(false, 0.0, 120.0);
    e.noteOn(60, 100); e.noteOn(64, 100); e.noteOn(67, 100);
    Buf b = run(e, 44100);           // one second at 120 BPM, 1/16 = 8 steps
    const int on = countOnsets(b, 0);
    CHECK(on >= 7 && on <= 9, "arp 1/16 at 120 BPM: %d onsets in 1 s (want 8)", on);
    CHECK(e.activeVoices() <= 2, "arp plays one note at a time (%d voices)", e.activeVoices());
    e.noteOff(60); e.noteOff(64); e.noteOff(67);
    run(e, 22050);
    CHECK(e.activeVoices() == 0, "arp stops on key-up");
    // with Hold, the arpeggio keeps going after the keys are up
    Engine h; h.prepare(kFs);
    Settings hs = s; hs.hold = true; h.set(hs); h.setTransport(false, 0.0, 120.0);
    h.noteOn(60, 100); h.noteOn(64, 100); run(h, 2000); h.noteOff(60); h.noteOff(64);
    Buf hb = run(h, 44100);
    CHECK(countOnsets(hb, 0) >= 7, "held arpeggio keeps playing: %d onsets", countOnsets(hb, 0));
    hs.hold = false; h.set(hs); h.holdChanged(); run(h, 22050);
    CHECK(h.activeVoices() == 0, "hold off stops the arpeggio: %d voices", h.activeVoices());
}

static void testSequencer()
{
    Engine e; e.prepare(kFs);
    Settings s = plainSaw(); s.seqMode = 1; s.release = 0; e.set(s);
    e.clearPattern();
    e.noteOn(60, 100); e.noteOn(64, 100); run(e, 441); e.noteOff(60); e.noteOff(64);   // a chord: one step
    run(e, 4410);
    e.noteOn(67, 100); run(e, 4410); e.noteOff(67);
    e.writeRest(); e.writeTie();
    e.noteOn(72, 100); run(e, 4410); e.noteOff(72);
    const Pattern& p = e.pattern();
    CHECK(p.len == 5, "pattern length %d (want 5)", p.len);
    CHECK(p.steps[0].n == 2 && p.steps[0].notes[0] == 60 && p.steps[0].notes[1] == 64, "step 1 is the chord");
    CHECK(p.steps[2].n == 0 && !p.steps[2].tie, "step 3 is a rest");
    CHECK(p.steps[3].tie, "step 4 is a tie");
    run(e, 44100);
    // play it from G (+7)
    s.seqMode = 2; e.set(s); e.allNotesOff(); e.setTransport(false, 0.0, 120.0);
    e.noteOn(67, 100);
    run(e, 64);
    CHECK(e.activeVoices() == 2, "step 1 plays the chord: %d voices", e.activeVoices());
    bool sawShifted = false;
    for (int i = 0; i < kVoices; ++i) sawShifted |= e.voice(i).active() && e.voice(i).note == 67;
    CHECK(sawShifted, "the pattern is transposed by the key (+7)");
    Buf b = run(e, 44100);
    CHECK(finite(b.L) && peakOf(b.L) > 0.01f, "sequencer plays");
    e.noteOff(67);
    run(e, 22050);
    CHECK(e.activeVoices() == 0, "sequencer stops on key-up: %d", e.activeVoices());
    // the memory is capped at 128 steps
    Engine c; c.prepare(kFs); c.set(s); c.clearPattern();
    for (int i = 0; i < 200; ++i) c.writeRest();
    CHECK(c.pattern().len == kMaxSteps, "128-step cap: %d", c.pattern().len);
}

static void testPresets()
{
    std::string bad;
    CHECK(presetIdsValid(bad), "preset sets an unknown parameter: %s", bad.c_str());
    for (const auto& p : presets())
    {
        const std::vector<float> v = presetValues(p);
        for (int i = 0; i < kNumParams; ++i)
            CHECK(v[i] >= kDefs[i].lo && v[i] <= kDefs[i].hi, "%s: %s = %g outside %d..%d", p.name, kDefs[i].id, v[i], kDefs[i].lo, kDefs[i].hi);
        Engine e; e.prepare(kFs);
        Settings s = fromPreset(p);
        e.set(s); e.setTransport(false, 0.0, 120.0);
        const int chord[3] = { 48, 55, 64 };
        for (int k : chord) e.noteOn(s.voiceMode == 0 ? k : 48, 100);
        Buf b = run(e, 66150);
        for (int k : chord) e.noteOff(k);
        Buf r = run(e, 22050);
        const float pk = peakOf(b.L) > peakOf(b.R) ? peakOf(b.L) : peakOf(b.R);
        const float rms = rmsOf(b.L, 0, 66150);
        std::printf("  %-24s peak %6.1f dBFS  rms %6.1f dBFS\n", p.name, db(pk), db(rms));
        CHECK(finite(b.L) && finite(b.R) && finite(r.L), "%s: NaN/Inf", p.name);
        CHECK(db(pk) < -0.5f && db(pk) > -24.0f, "%s: peak %.1f dBFS outside -24..-0.5", p.name, db(pk));
    }
}


// ---- 0.3.0 -------------------------------------------------------------------------------------------------------------
static Settings plainInit() { Settings s; s.chorus = false; s.drift = 0; s.lfoDelay = 0; return s; }

static int voicesSounding(const Engine& e) { int n = 0; for (int i = 0; i < kVoices; ++i) n += e.voice(i).active() ? 1 : 0; return n; }

static void testDcoSwitches()
{
    // DCO LFO deep and fast: with DCO-1's switch off and DCO-2 silent in the mix, the pitch must not wobble
    auto wobble = [](bool d1Lfo) {
        Engine e; e.prepare(kFs);
        Settings s = plainInit(); s.mix = 0; s.dcoLfo = 127; s.lfoRate = 100; s.d1Lfo = d1Lfo; s.cutoff = 127;
        e.set(s); e.noteOn(60, 100);
        run(e, 4410);
        float lo = 1e9f, hi = 0;
        for (int k = 0; k < 40; ++k) { run(e, 256); lo = std::min(lo, e.voice(0).inc1); hi = std::max(hi, e.voice(0).inc1); }
        return hi / lo;
    };
    CHECK(wobble(true) > 1.2f, "DCO-1 LFO on moves DCO-1: ratio %.3f", wobble(true));
    CHECK(wobble(false) < 1.001f, "DCO-1 LFO off holds DCO-1: ratio %.4f", wobble(false));
    // old patches: DCO MOD TO = DCO-2 still turns DCO-1's modulation off
    Engine e; e.prepare(kFs);
    Settings s = plainInit(); s.dcoEnv = 127; s.dcoModTo = 1; e.set(s); e.noteOn(60, 100); run(e, 2000);
    const float r1 = e.voice(0).inc1 * kFs / 261.6256f, r2 = e.voice(0).inc2 * kFs / 261.6256f;
    CHECK(std::fabs(r1 - 1.0f) < 0.01f && r2 > 1.5f, "DCO MOD TO DCO-2: DCO-1 %.3f, DCO-2 %.3f", r1, r2);
    s.dcoModTo = 0; s.d2Env = false; e.set(s); run(e, 256);
    CHECK(e.voice(0).inc1 * kFs / 261.6256f > 1.5f && std::fabs(e.voice(0).inc2 * kFs / 261.6256f - 1.0f) < 0.02f,
          "DCO-2 ENV off: only DCO-1 bends");
}

static void testPwmAndEnv2()
{
    // pulse width: the share of each cycle above the mean follows the knob; full PWM stays finite
    auto duty = [](float pw, float pwm) {
        Engine e; e.prepare(kFs);
        Settings s = plainInit(); s.d1Wave = 1; s.mix = 0; s.d1Pw = pw; s.pwm = pwm; s.cutoff = 127; s.reso = 0; s.lfoRate = 90;
        e.set(s); e.noteOn(48, 100);
        Buf b = run(e, 22050);
        double mean = 0; for (int i = 4410; i < 22050; ++i) mean += b.L[i];
        mean /= (22050 - 4410);
        int up = 0; for (int i = 4410; i < 22050; ++i) up += b.L[i] > mean ? 1 : 0;
        return std::make_pair((float)up / (22050 - 4410), finite(b.L));
    };
    CHECK(duty(120, 0).first < 0.2f && duty(10, 0).first > 0.35f, "pulse width follows the knob: %.2f / %.2f",
          duty(120, 0).first, duty(10, 0).first);
    CHECK(duty(65, 127).second, "PWM full depth stays finite");
    // ENV-2 on the VCA: ENV-1 decays to silence fast, ENV-2 sustains, so the voice keeps sounding
    Engine e; e.prepare(kFs);
    Settings s = plainInit(); s.decay = 10; s.sustain = 0; s.vcaEnv = 1; s.e2Sustain = 127; e.set(s);
    e.noteOn(60, 100);
    Buf b = run(e, 44100);
    CHECK(rmsOf(b.L, 30000, 44100) > 0.01f, "ENV-2 holds the VCA open: %.4f", rmsOf(b.L, 30000, 44100));
    s.vcaEnv = 0; Engine f; f.prepare(kFs); f.set(s); f.noteOn(60, 100);
    Buf c = run(f, 44100);
    CHECK(rmsOf(c.L, 30000, 44100) < rmsOf(b.L, 30000, 44100) * 0.2f, "ENV-1 on the VCA decays away");
    e.noteOff(60); run(e, 44100 * 2);
    CHECK(e.activeVoices() == 0, "ENV-2 voice ends after its release");
}

static void testKeyAssignChordVel()
{
    // Rotary: three separate notes land on three different voices in turn, even after release
    Engine e; e.prepare(kFs);
    Settings s = plainInit(); s.keyAssign = 1; s.release = 0; e.set(s);
    int used[3];
    for (int k = 0; k < 3; ++k)
    {
        e.noteOn(60, 100); run(e, 256);
        for (int i = 0; i < kVoices; ++i) if (e.voice(i).gate) used[k] = i;
        e.noteOff(60); run(e, 256);
    }
    CHECK(used[0] != used[1] && used[1] != used[2], "rotary walks the voices: %d %d %d", used[0], used[1], used[2]);
    // Poly 2: the same note again reuses the lowest voice
    Engine f; f.prepare(kFs); s.keyAssign = 2; s.release = 60; f.set(s);
    f.noteOn(62, 100); run(f, 2000); f.noteOff(62); run(f, 256); f.noteOn(64, 100); run(f, 256);
    CHECK(f.voice(0).gate && f.voice(0).note == 64, "poly 2 takes the lowest voice");
    // chord memory: one key plays the stored chord; learning takes the held keys
    Engine c; c.prepare(kFs); s = plainInit(); c.set(s);
    c.noteOn(60, 100); c.noteOn(63, 100); c.noteOn(67, 100); c.noteOn(70, 100);
    CHECK(c.learnChord() && c.chordSize() == 4 && c.chordOffset(3) == 10, "learn a four-note chord: %d", c.chordSize());
    c.allNotesOff(); run(c, 44100);
    s.chord = true; c.set(s); c.noteOn(50, 100); run(c, 256);
    CHECK(voicesSounding(c) == 4, "one key, four voices: %d", voicesSounding(c));
    c.noteOff(50); run(c, 44100 * 2);
    CHECK(c.activeVoices() == 0, "the chord ends on key-up");
    // velocity to VCA only: the filter does not move with velocity
    Engine v1; v1.prepare(kFs); s = plainInit(); s.velocity = 127; s.velDest = 2; v1.set(s); v1.noteOn(60, 20); run(v1, 512);
    Engine v2; v2.prepare(kFs); v2.set(s); v2.noteOn(60, 127); run(v2, 512);
    CHECK(std::fabs(v1.voice(0).G - v2.voice(0).G) < 1e-4f, "VCA-only velocity leaves the filter alone");
}

static void testAssign()
{
    Engine e; e.prepare(kFs);
    Settings s = plainInit(); s.cutoff = 40; s.asgSrc[0] = 1; s.asgDst[0] = 0; s.asgAmt[0] = 127; e.set(s);
    e.noteOn(60, 100); run(e, 512);
    const float g0 = e.voice(0).G;
    e.modWheel(127); run(e, 512);
    CHECK(e.voice(0).G > g0 * 2.0f, "wheel -> cutoff opens the filter: %.4f -> %.4f", g0, e.voice(0).G);
    s.asgSrc[0] = 2; s.asgDst[0] = 8; s.asgAmt[0] = 0; e.set(s); e.modWheel(0);
    e.pressure(127); Buf b = run(e, 4410);
    CHECK(rmsOf(b.L, 2000, 4410) < 0.003f, "pressure -> VCA level, negative, closes the VCA: %.4f", rmsOf(b.L, 2000, 4410));
}

static void testEditor()
{
    Engine e; e.prepare(kFs);
    Settings s = plainInit(); s.seqEdit = true; s.seqCursor = 1; e.set(s);
    // step entry: a chord, then a single note; the cursor advance is reported
    e.noteOn(60, 100); e.noteOn(64, 100); run(e, 256);
    CHECK(e.takeEditAdvance() == 1 && e.pattern().len == 1 && e.pattern().steps[0].n == 2, "chord entered at step 1");
    e.noteOff(60); e.noteOff(64); run(e, 4410);
    s.seqCursor = 2; e.set(s); e.noteOn(67, 100); run(e, 256); e.noteOff(67);
    CHECK(e.pattern().len == 2 && e.pattern().steps[1].notes[0] == 67, "note entered at step 2");
    e.stepNudge(1, 12);
    CHECK(e.pattern().steps[1].notes[0] == 79, "octave up");
    e.stepNudge(0, -1);
    CHECK(e.pattern().steps[0].notes[0] == 59 && e.pattern().steps[0].notes[1] == 63, "whole chord down a semitone");
    e.stepInsert(0);
    CHECK(e.pattern().len == 3 && e.pattern().steps[1].n == 2, "insert copies the step");
    e.stepTie(1);
    CHECK(e.pattern().steps[1].tie, "tie");
    e.stepRest(3);
    CHECK(e.pattern().len == 4 && e.pattern().steps[3].n == 0, "rest at the end appends");
    e.stepDelete(0);
    CHECK(e.pattern().len == 3 && !e.pattern().steps[0].tie, "delete; a tie can never be first");
    e.stepNudge(5, 1); e.stepDelete(9); e.stepTie(0);
    CHECK(e.pattern().len == 3, "edits past the end are ignored");
    {
        Engine f; f.prepare(kFs);
        Settings q = plainInit(); q.seqEdit = true; q.seqCursor = 7; f.set(q);
        f.noteOn(60, 100); run(f, 256); f.noteOff(60);
        CHECK(f.pattern().len == 7 && f.pattern().steps[5].n == 0 && f.pattern().steps[6].n == 1, "a gap fills with rests");
        f.stepRest(120);
        CHECK(f.pattern().len == 8, "far past the end appends: %d", f.pattern().len);
    }
    // overwrite at a cursor inside the pattern
    s.seqCursor = 2; e.set(s); e.noteOn(40, 100); run(e, 256); e.noteOff(40);
    CHECK(e.pattern().len == 3 && e.pattern().steps[1].n == 1 && e.pattern().steps[1].notes[0] == 40, "entry replaces the step");
    // the edited pattern plays
    s.seqEdit = false; s.seqMode = 2; e.set(s); e.allNotesOff();
    e.noteOn(60, 100); Buf b = run(e, 44100);
    CHECK(finite(b.L) && peakOf(b.L) > 0.01f, "edited pattern plays");
}

static void testJx3p()
{
    // every factory program survives Juicez -> tone -> Juicez for the parameters the original has
    for (const auto& p : presets())
    {
        std::vector<float> v = presetValues(p);
        const Tone t = valuesToTone(v.data());
        CHECK(toneValid(t), "%s: tone valid", p.name);
        float w[kNumParams];
        toneToValues(t, w);
        const int sw[] = { kD1Range, kD1Wave, kD2Range, kD2Wave, kXMod, kD2Tune, kHpf, kVcfEnvPol, kVcaMode, kLfoWave, kChorus, kDcoEnvPol };
        for (int i : sw) CHECK(std::lround(w[i]) == std::lround(v[i]), "%s: %s %g -> %g", p.name, kDefs[i].id, v[i], w[i]);
        const int kn[] = { kD2Fine, kDcoEnv, kDcoLfo, kMix, kReso, kCutoff, kVcfEnv, kVcfLfo, kKeyFollow, kVcaLevel, kLfoRate, kLfoDelay,
                           kAttack, kDecay, kSustain, kRelease };
        for (int i : kn) CHECK(std::fabs(w[i] - v[i]) <= 0.5f, "%s: %s %g -> %g", p.name, kDefs[i].id, v[i], w[i]);
    }
    // a bank as the Tauntek firmware frames it (7 bytes + 32 x 42 nibbles), both nibble orders, with and without a
    // checksum byte, and as our own tool writes it
    std::vector<Tone> tones;
    for (size_t i = 0; i < 32; ++i) tones.push_back(valuesToTone(presetValues(presets()[i % presets().size()]).data()));
    for (int variant = 0; variant < 4; ++variant)
    {
        const bool lowFirst = variant & 1, check = variant & 2;
        std::vector<uint8_t> f = { 0xF0, 0x41, 0x35, 0x00, 0x21 };
        if (!check) f.push_back(0x20);
        for (const Tone& t : tones)
            for (uint8_t b : t) { f.push_back(lowFirst ? (b & 15) : (b >> 4)); f.push_back(lowFirst ? (b >> 4) : (b & 15)); }
        if (check) f.push_back(0x11);
        f.push_back(0xF7);
        if (!check) CHECK(f.size() == 1351, "Tauntek-sized bank: %d bytes", (int)f.size());
        std::vector<Tone> got;
        CHECK(parseBankBytes(f, got) == 32, "variant %d reads 32 tones: %d", variant, (int)got.size());
        bool same = got.size() == 32;
        for (size_t i = 0; same && i < 32; ++i) same = got[i] == tones[i];
        CHECK(same, "variant %d: every byte back", variant);
    }
    // raw 26-byte tape records
    std::vector<uint8_t> raw;
    for (int i = 0; i < 16; ++i)
    {
        uint8_t r[26] = { 0x80, 0, 2, (uint8_t)i };
        std::memcpy(r + 4, tones[(size_t)i].data(), 21);
        unsigned sum = 0; for (int k = 0; k < 25; ++k) sum += r[k];
        r[25] = (uint8_t)sum;
        raw.insert(raw.end(), r, r + 26);
    }
    std::vector<Tone> got;
    CHECK(parseBankBytes(raw, got) == 16 && got[5] == tones[5], "raw tape records");
    // junk is refused
    std::vector<uint8_t> junk = { 0xF0, 0x43, 0x10, 0x7F, 0x7F, 0x00, 0x13, 0xF7 };
    got.clear();
    CHECK(parseBankBytes(junk, got) == 0, "junk SysEx gives no patches");
    // a synthesized tape dump (one cycle per bit, 882 / 3675 Hz, 11-bit frames, every record twice), at 44.1 kHz
    dsp::WavData w; w.sampleRate = 44100; w.channels.resize(1);
    auto& x = w.channels[0];
    double ph = 0.0;
    auto cycle = [&](double hz) { const int n = (int)std::lround(44100.0 / hz); for (int k = 0; k < n; ++k) { x.push_back(0.6f * (float)std::sin(ph)); ph += 6.283185307 / n; } ph = 0.0; };
    for (int k = 0; k < 4096; ++k) cycle(882.0);
    for (int i = 0; i < 32; ++i)
        for (int copy = 0; copy < 2; ++copy)
        {
            uint8_t r[26] = { 0x80, 0, (uint8_t)(2 + i / 16), (uint8_t)(i % 16) };
            std::memcpy(r + 4, tones[(size_t)i].data(), 21);
            unsigned sum = 0; for (int k = 0; k < 25; ++k) sum += r[k];
            r[25] = (uint8_t)sum;
            for (uint8_t b : r)
            {
                cycle(3675.0);
                for (int k = 0; k < 8; ++k) cycle(((b >> k) & 1) ? 882.0 : 3675.0);
                cycle(882.0); cycle(882.0);
            }
        }
    for (int k = 0; k < 200; ++k) cycle(882.0);
    for (size_t i = 0; i < x.size(); ++i) x[i] += 0.02f * (float)std::sin(i * 0.37);   // a little hum and hiss
    got.clear();
    const int nt = decodeTape(w, got);
    bool same = nt == 32;
    for (size_t i = 0; same && i < 32; ++i) same = got[i] == tones[i];
    CHECK(same, "tape dump decodes every patch: %d", nt);
    CHECK(placeLabel(0, 32) == "C-1" && placeLabel(31, 32) == "D-16" && placeLabel(16, 64) == "B-1", "bank labels");
}

static void testGenerator()
{
    GenRng r;
    for (int type = 0; type <= 9; ++type)
        for (int n = 0; n < 20; ++n)
        {
            std::vector<float> v = presetValues(presets()[0]);
            v[kVolume] = 77;
            generatePatch(type, r, v.data());
            bool inRange = v[kVolume] == 77;
            for (int i = 0; i < kNumParams; ++i) inRange &= v[i] >= kDefs[i].lo && v[i] <= kDefs[i].hi;
            CHECK(inRange, "generator type %d keeps every value in range and leaves Volume", type);
            if (n == 0)
            {
                Engine e; e.prepare(kFs); e.set(settingsFrom(v.data()));
                e.noteOn(48, 100); e.noteOn(55, 100); e.noteOn(64, 100);
                Buf b = run(e, 44100);
                CHECK(finite(b.L) && peakOf(b.L) < 1.0f, "generated type %d plays cleanly (peak %.2f)", type, peakOf(b.L));
            }
        }
}

static void testCpu()
{
    Engine e; e.prepare(kFs);
    Settings s = fromPreset(presets()[1]); s.xmod = 1; s.reso = 90; e.set(s);
    for (int n = 0; n < 6; ++n) e.noteOn(48 + n * 3, 100);
    const int secs = 10;
    std::vector<float> L(128), R(128);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < secs * 44100 / 128; ++i) e.render(L.data(), R.data(), 128);
    const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  CPU: six voices with sync + chorus, %d s of audio in %.3f s (%.2f %% of one desktop core)\n", secs, el, 100.0 * el / secs);
    CHECK(el / secs < 0.05, "six voices under 5 %% of a desktop core (%.2f %%)", 100.0 * el / secs);
}

int main()
{
    std::printf("Juicez DSP tests\n");
    testPitch();
    testVoicesAndRelease();
    testHold();
    testFilter();
    testOutputStage();
    testCrossMod();
    testUnisonSolo();
    testArp();
    testSequencer();
    testPresets();
    testDcoSwitches();
    testPwmAndEnv2();
    testKeyAssignChordVel();
    testAssign();
    testEditor();
    testJx3p();
    testGenerator();
    testCpu();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

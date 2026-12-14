// dsp_test.cpp - Juicez engine tests: pitch, voices, envelopes, filter, sync/metal, hold, arpeggiator, sequencer,
// every program's level, and CPU. Runs without a host: python tools/run_tests.py (or tools/check_linux.sh under ASan).
//
// SPDX-License-Identifier: MIT
#include "juicez_engine.h"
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
    Settings s;
    s.volume = v[kVolume]; s.d1Range = (int)v[kD1Range]; s.d1Wave = (int)v[kD1Wave]; s.d2Range = (int)v[kD2Range];
    s.d2Wave = (int)v[kD2Wave]; s.xmod = (int)v[kXMod]; s.d2Tune = (int)v[kD2Tune]; s.d2Fine = v[kD2Fine];
    s.dcoLfo = v[kDcoLfo]; s.dcoEnv = v[kDcoEnv]; s.dcoEnvPol = (int)v[kDcoEnvPol]; s.dcoModTo = (int)v[kDcoModTo];
    s.mix = v[kMix]; s.hpf = (int)v[kHpf]; s.cutoff = v[kCutoff]; s.reso = v[kReso]; s.vcfEnv = v[kVcfEnv];
    s.vcfEnvPol = (int)v[kVcfEnvPol]; s.vcfLfo = v[kVcfLfo]; s.keyFollow = v[kKeyFollow]; s.vcaMode = (int)v[kVcaMode];
    s.vcaLevel = v[kVcaLevel]; s.attack = v[kAttack]; s.decay = v[kDecay]; s.sustain = v[kSustain]; s.release = v[kRelease];
    s.lfoWave = (int)v[kLfoWave]; s.lfoDelay = v[kLfoDelay]; s.lfoRate = v[kLfoRate]; s.chorus = v[kChorus] >= 0.5f;
    s.bendRange = (int)v[kBendRange]; s.modWheelDepth = v[kModWheel]; s.hold = v[kHold] >= 0.5f; s.transpose = (int)v[kTranspose];
    s.voiceMode = (int)v[kVoiceMode]; s.glide = v[kGlide]; s.uniDetune = v[kUniDetune]; s.drift = v[kDrift];
    s.velocity = v[kVelocity]; s.arp = (int)v[kArp]; s.arpRate = (int)v[kArpRate]; s.arpOct = (int)v[kArpOct];
    s.arpGate = v[kArpGate]; s.seqMode = (int)v[kSeqMode]; s.seqRate = (int)v[kSeqRate];
    return s;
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
    testCrossMod();
    testUnisonSolo();
    testArp();
    testSequencer();
    testPresets();
    testCpu();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

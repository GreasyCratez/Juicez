// Juicez.cpp - Juicez: a six-voice DCO polysynth for standalone MPCs in the style of the JX-3P (1983): two DCOs with
// sync and metal cross-mod, a 24 dB resonant filter with a four-step high-pass, one ADSR, LFO, stereo chorus, and the
// original's polyphonic step-sequencer memory, plus an arpeggiator, unison and solo modes.
//
// SPDX-License-Identifier: MIT
//
// The DSP lives in src/juicez_engine.h, the parameter list in src/juicez_params.h, the programs in
// src/juicez_presets.h (all shared with the tests). This file maps parameters to the engine, feeds it MIDI
// sample-accurately, and keeps the sequencer memory in the saved state.
//
// Threads (the house rules): Juicez never writes its own parameters and never calls the host from process(), with one
// exception: after a preset pick it reports the new values so the MPC's on-screen knobs follow (gc_preset_report.h).
//   * SEQ REST / SEQ TIE act on any change of their switch (each touch flips it), so nothing has to reset them.
//   * The sequencer memory is owned by the audio thread. A state save reads a published copy (seqlock); a state load
//     is staged and swapped in at the start of the next block.
//   * prepare()/reset() can arrive on the UI thread while process() runs, so they only raise flags.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "juicez_engine.h"
#include "juicez_params.h"
#include "juicez_presets.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>   // std::this_thread::yield only: Juicez starts no threads
#include <vector>

using namespace jcz;

class Juicez : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Juicez";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('J', 'c', 'e', 'z');   // == "uid" in plugin.json; never changes
        i.version = 100;                                // 0.1.0
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    Juicez() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        for (int i = 0; i < kNumParams; ++i)
        {
            const ParamDef& d = kDefs[i];
            switch (d.kind)
            {
                case Kind::Knob: addParam(floatParam(d.id, d.name, (float)d.lo, (float)d.hi, (float)d.def, "", 0)); break;
                case Kind::Int: addParam(intParam(d.id, d.name, d.lo, d.hi, d.def)); break;
                case Kind::Bool: addParam(boolParam(d.id, d.name, d.def != 0)); break;
                case Kind::Choice:
                {
                    std::vector<std::string> c;
                    for (int k = 0; k <= d.hi - d.lo; ++k) c.emplace_back(d.choices[k]);
                    addParam(choiceParam(d.id, d.name, std::move(c), d.def));
                    break;
                }
            }
        }
        if (numParams() != kNumParams) mpc::log("Juicez: parameter count mismatch");
        for (const auto& p : presets()) addProgram(p.name, presetValues(p));
        seqVersion_.store(0);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 44100.0, std::memory_order_release);
    }
    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        const double fs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (fs > 0.0) { engine_.prepare((float)fs); first_ = true; }
        if (resetPending_.exchange(false, std::memory_order_acq_rel)) engine_.allNotesOff();
        takeStagedPattern();

        Settings s = settingsFromParams();
        // switch edges (on the audio thread only)
        if (first_ || resyncEdges_.exchange(false, std::memory_order_acq_rel))
        {
            lastRest_ = getBool(kSeqRest); lastTie_ = getBool(kSeqTie); lastSeqMode_ = s.seqMode; lastHold_ = s.hold;
            first_ = false;
        }
        const bool sw = s.seqMode != lastSeqMode_;
        if (sw && s.seqMode == 1) { engine_.allNotesOff(); engine_.clearPattern(); patternDirty_ = true; }
        if (sw) engine_.allNotesOff();
        engine_.set(s);
        if (s.hold != lastHold_) engine_.holdChanged();
        if (s.seqMode == 1)
        {
            if (getBool(kSeqRest) != lastRest_) { engine_.writeRest(); patternDirty_ = true; }
            if (getBool(kSeqTie) != lastTie_) { engine_.writeTie(); patternDirty_ = true; }
        }
        lastRest_ = getBool(kSeqRest); lastTie_ = getBool(kSeqTie); lastSeqMode_ = s.seqMode; lastHold_ = s.hold;

        const auto& t = ctx.transport;
        engine_.setTransport(t.valid && t.playing && t.ppqValid, t.ppqPos, t.tempoValid ? t.bpm : 120.0);

        // render up to each MIDI event, then apply it
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : scratch_;
        int pos = 0;
        for (int e = 0; e <= ctx.numMidiEvents; ++e)
        {
            const int until = e < ctx.numMidiEvents ? std::clamp(ctx.midi[e].sampleOffset, pos, ctx.numFrames) : ctx.numFrames;
            while (pos < until)
            {
                const int m = std::min(until - pos, 1024);
                engine_.render(outL + pos, outR + pos, m);
                pos += m;
            }
            if (e < ctx.numMidiEvents) handleMidi(ctx.midi[e]);
        }
        publishPattern();
    }

    // ---- state: parameters (framework) + the sequencer memory ----
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        Pattern p;
        for (;;)
        {
            const uint32_t v0 = seqVersion_.load(std::memory_order_acquire);
            if (v0 & 1u) { std::this_thread::yield(); continue; }
            std::memcpy(&p, &pub_, sizeof p);
            std::atomic_thread_fence(std::memory_order_acquire);
            if (seqVersion_.load(std::memory_order_relaxed) == v0) break;
        }
        const int len = std::clamp(p.len, 0, kMaxSteps);
        out.push_back('J'); out.push_back('S'); out.push_back('Q'); out.push_back(1);   // tag + format version
        out.push_back((uint8_t)len);
        for (int i = 0; i < len; ++i)
        {
            const Step& st = p.steps[i];
            out.push_back((uint8_t)(st.n | (st.tie ? 0x80 : 0)));
            for (int k = 0; k < kStepNotes; ++k) out.push_back(st.notes[k]);
        }
    }
    void loadExtraState(const uint8_t* data, size_t size) override
    {
        Pattern p;
        p.len = 0;
        if (data != nullptr && size >= 5 && data[0] == 'J' && data[1] == 'S' && data[2] == 'Q' && data[3] == 1)
        {
            const int len = std::min<int>(data[4], kMaxSteps);
            size_t pos = 5;
            for (int i = 0; i < len && pos + 1 + kStepNotes <= size; ++i)
            {
                Step st;
                st.n = (int8_t)std::min(data[pos] & 0x7f, kStepNotes);
                st.tie = (data[pos] & 0x80) != 0;
                for (int k = 0; k < kStepNotes; ++k) st.notes[k] = (uint8_t)std::min<int>(data[pos + 1 + k], 127);
                pos += 1 + kStepNotes;
                p.steps[p.len++] = st;
            }
        }
        // stage it: the audio thread swaps it in at its next block
        for (;;)
        {
            int idle = kIdle, ready = kReady;
            if (stage_.compare_exchange_strong(idle, kWriting) || stage_.compare_exchange_strong(ready, kWriting)) break;
            std::this_thread::yield();   // the audio thread is copying (a few microseconds)
        }
        std::memcpy(&staged_, &p, sizeof p);
        stage_.store(kReady, std::memory_order_release);
        // publish at once too, so a save straight after a load returns what was loaded
        writePub(p);
        resyncEdges_.store(true, std::memory_order_release);
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        char buf[32];
        const int iv = (int)std::lround(v);
        switch (index)
        {
            case kD2Tune: case kTranspose:
                if (iv == 0) out = "0"; else { std::snprintf(buf, sizeof buf, "%+d st", iv); out = buf; }
                return true;
            case kD2Fine:
                std::snprintf(buf, sizeof buf, "%+.0f ct", (v - 64.0f) / 63.0f * 50.0f); out = buf; return true;
            case kAttack:
                return ms(envTimeMs(v, 1.0f, 12.0f), out);
            case kDecay: case kRelease:
                return ms(envTimeMs(v, 3.0f, 11.7f), out);
            case kLfoRate:
                std::snprintf(buf, sizeof buf, "%.2f Hz", (double)(0.06f * std::exp2(v / 127.0f * 8.6f))); out = buf; return true;
            case kLfoDelay:
                if (iv <= 0) { out = "Off"; return true; }
                return ms((v / 127.0f) * (v / 127.0f) * 4000.0f, out);
            case kGlide:
                if (iv <= 0) { out = "Off"; return true; }
                return ms(envTimeMs(v, 4.0f, 9.0f), out);
            case kArpGate:
                std::snprintf(buf, sizeof buf, "%d %%", (int)std::lround(std::max(5.0f, v / 1.27f))); out = buf; return true;
            case kArpOct:
                std::snprintf(buf, sizeof buf, "%d oct", iv); out = buf; return true;
            case kCutoff:
            {
                const float hz = 16.0f * std::exp2(v / 127.0f * 10.2f);
                if (hz >= 1000.0f) std::snprintf(buf, sizeof buf, "%.1f kHz", (double)hz / 1000.0);
                else std::snprintf(buf, sizeof buf, "%d Hz", (int)std::lround(hz));
                out = buf; return true;
            }
            default: break;
        }
        if (index >= 0 && index < kNumParams && kDefs[index].kind == Kind::Knob)
        {
            std::snprintf(buf, sizeof buf, "%d", iv); out = buf; return true;
        }
        return false;
    }

private:
    static bool ms(float t, std::string& out)
    {
        char buf[24];
        if (t >= 1000.0f) std::snprintf(buf, sizeof buf, "%.2f s", (double)t / 1000.0);
        else std::snprintf(buf, sizeof buf, "%d ms", (int)std::lround(t));
        out = buf;
        return true;
    }

    Settings settingsFromParams() const
    {
        Settings s;
        s.volume = get(kVolume);
        s.d1Range = getInt(kD1Range); s.d1Wave = getInt(kD1Wave);
        s.d2Range = getInt(kD2Range); s.d2Wave = getInt(kD2Wave); s.xmod = getInt(kXMod); s.d2Tune = getInt(kD2Tune);
        s.d2Fine = get(kD2Fine);
        s.dcoLfo = get(kDcoLfo); s.dcoEnv = get(kDcoEnv); s.dcoEnvPol = getInt(kDcoEnvPol); s.dcoModTo = getInt(kDcoModTo);
        s.mix = get(kMix); s.hpf = getInt(kHpf); s.cutoff = get(kCutoff); s.reso = get(kReso);
        s.vcfEnv = get(kVcfEnv); s.vcfEnvPol = getInt(kVcfEnvPol); s.vcfLfo = get(kVcfLfo); s.keyFollow = get(kKeyFollow);
        s.vcaMode = getInt(kVcaMode); s.vcaLevel = get(kVcaLevel);
        s.attack = get(kAttack); s.decay = get(kDecay); s.sustain = get(kSustain); s.release = get(kRelease);
        s.lfoWave = getInt(kLfoWave); s.lfoDelay = get(kLfoDelay); s.lfoRate = get(kLfoRate);
        s.chorus = getBool(kChorus); s.bendRange = getInt(kBendRange); s.modWheelDepth = get(kModWheel);
        s.hold = getBool(kHold); s.transpose = getInt(kTranspose);
        s.voiceMode = getInt(kVoiceMode); s.glide = get(kGlide); s.uniDetune = get(kUniDetune); s.drift = get(kDrift);
        s.velocity = get(kVelocity);
        s.arp = getInt(kArp); s.arpRate = getInt(kArpRate); s.arpOct = getInt(kArpOct); s.arpGate = get(kArpGate);
        s.seqMode = getInt(kSeqMode); s.seqRate = getInt(kSeqRate);
        return s;
    }

    void handleMidi(const mpc::MidiEvent& e)
    {
        if (e.isAllNotesOff()) { engine_.allNotesOff(); return; }
        if (e.isNoteOn())
        {
            const bool writing = engine_.settings().seqMode == 1;
            engine_.noteOn(e.note(), e.velocity());
            if (writing) patternDirty_ = true;
        }
        else if (e.isNoteOff()) engine_.noteOff(e.note());
        else if (e.isPitchBend()) engine_.pitchBend(e.pitchBend());
        else if (e.isController())
        {
            if (e.controller() == 1) engine_.modWheel(e.controllerValue());
            else if (e.controller() == 64) engine_.holdPedal(e.controllerValue() >= 64);
        }
    }

    // ---- sequencer memory hand-over ----
    enum { kIdle = 0, kWriting = 1, kReady = 2, kReading = 3 };
    void takeStagedPattern()
    {
        int ready = kReady;
        if (stage_.compare_exchange_strong(ready, kReading, std::memory_order_acq_rel))
        {
            engine_.allNotesOff();
            engine_.setPattern(staged_);
            stage_.store(kIdle, std::memory_order_release);
        }
    }
    void publishPattern()
    {
        if (!patternDirty_) return;
        patternDirty_ = false;
        writePub(engine_.pattern());
    }
    void writePub(const Pattern& p)
    {
        // seqlock writer. Two writers never overlap in practice (the audio thread, or a load that has no block
        // running alongside it on the MPC); the odd count makes a concurrent save retry rather than read a torn copy.
        seqVersion_.fetch_add(1, std::memory_order_acq_rel);
        std::memcpy(&pub_, &p, sizeof p);
        seqVersion_.fetch_add(1, std::memory_order_release);
    }

    Engine engine_;
    float scratch_[8192] = {};
    std::atomic<double> pendingFs_{ 44100.0 };
    std::atomic<bool> resetPending_{ false }, resyncEdges_{ false };
    bool first_ = true, lastRest_ = false, lastTie_ = false, lastHold_ = false, patternDirty_ = false;
    int lastSeqMode_ = 0;
    Pattern staged_, pub_;
    std::atomic<int> stage_{ kIdle };
    std::atomic<uint32_t> seqVersion_{ 0 };
};

GC_PLUGIN_ENTRY(Juicez)

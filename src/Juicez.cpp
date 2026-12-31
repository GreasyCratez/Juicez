// Juicez.cpp - Juicez: a six-voice DCO polysynth for standalone MPCs in the style of the JX-3P (1983): two DCOs with
// sync and metal cross-mod, a 24 dB resonant filter with a four-step high-pass, ADSR, LFO, stereo chorus, and the
// original's polyphonic step-sequencer memory, plus an arpeggiator, unison and solo modes.
// 0.3.0 adds the rest of the programmer and a modern programmer's extras: per-DCO LFO / ENV switches, pulse width and
// PWM, ENV-2, key assign modes, velocity routing, LFO key sync, two ASSIGN slots, chord memory, a patch generator, a
// patch memory that reads JX-3P banks (SysEx, raw records, tape-dump WAVs) and a sequencer editor with a step list.
//
// SPDX-License-Identifier: MIT
//
// The DSP lives in src/juicez_engine.h, the parameter list in src/juicez_params.h, the programs in
// src/juicez_presets.h, the JX-3P bank reader in src/juicez_jx3p.h, the generator in src/juicez_patchgen.h (all shared
// with the tests). This file maps parameters to the engine, feeds it MIDI sample-accurately, keeps the sequencer memory
// and chord memory in the saved state, and runs the PATCH and SEQ pages.
//
// Threads (the house rules):
//   * Buttons that do something (SEQ REST / TIE, the editor's steps, GENERATE, PREV / NEXT) act on any change of their
//     switch (each touch flips it), so nothing has to reset them.
//   * Juicez writes its own parameters in three cases only, all on the audio thread and all started by the player:
//     a patch pick on the PATCH page (after the knob has stood still for kSettle frames), GENERATE, and the SEQ
//     cursor moving on after a step is entered. Each written parameter is then reported to the host
//     (audioMasterAutomate, at most kPerBlock a block) so the MPC's knobs follow, as after a preset pick.
//   * A state load or a preset pick never triggers a patch load or a button: both end in reset(), after which every
//     edge is taken again from the new values.
//   * The sequencer memory is owned by the audio thread. A state save and the display texts read a published copy
//     (seqlock); a state load is staged and swapped in at the start of the next block.
//   * prepare()/reset() can arrive on the UI thread while process() runs, so they only raise flags.
//   * The JX-3P banks are read once, in the constructor (file I/O is allowed there); the audio thread only reads them.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "juicez_engine.h"
#include "juicez_jx3p.h"
#include "juicez_params.h"
#include "juicez_patchgen.h"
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

namespace {
constexpr int kFactorySlots = 160;                     // PATCH 0..159: the built-in programs (150; keys A-H show 1-128)
constexpr int kImportSlots = 512 - kFactorySlots;      // PATCH 160..511: JX-3P banks from Content/Patches
constexpr int kSettle = 2048;                          // a turned PATCH knob must stand still this long (~45 ms)
constexpr int kPerBlock = 48;                          // host reports per block

const char* noteName(int n, char* buf, size_t cap)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    std::snprintf(buf, cap, "%s%d", names[((n % 12) + 12) % 12], n / 12 - 1);
    return buf;
}
}  // namespace

class Juicez : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Juicez";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('J', 'c', 'e', 'z');   // == "uid" in plugin.json; never changes
        i.version = 6020;                               // 0.6.2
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
                    for (int k = 0; k <= d.hi - d.lo; ++k) c.emplace_back(choiceName(i, k));
                    addParam(choiceParam(d.id, d.name, std::move(c), d.def));
                    break;
                }
            }
        }
        if (numParams() != kNumParams) mpc::log("Juicez: parameter count mismatch");
        const auto& list = presets();
        for (size_t p = 0; p < list.size() && p < (size_t)kFactorySlots; ++p)
        {
            std::vector<float> v = presetValues(list[p]);
            v[kPatch] = (float)p;                       // the PATCH page shows the program picked in the PRESET menu
            factory_.push_back(v);
            addProgram(list[p].name, v);
        }
        // JX-3P banks the player copied into Content/Patches (read once, here)
        imports_.reserve(kImportSlots);
        importFiles_ = loadPatchFolder(mpc::contentPath("Patches"), imports_, kImportSlots);
        for (const std::string& d : { mpc::contentPath("Banks"), mpc::pluginFolder() + "/Banks" })      // the GreasyCratez standard place
            importFiles_ += loadPatchFolder(d, imports_, kImportSlots);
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
        if (fs > 0.0) { engine_.prepare((float)fs); fs_ = (float)fs; first_ = true; }
        // reset() follows every preset pick, state load and resume: a pick writes every parameter, the one-touch
        // buttons too, so the buttons' edges are taken again rather than read as touches
        const bool wasReset = resetPending_.exchange(false, std::memory_order_acq_rel);
        if (wasReset) engine_.allNotesOff();
        takeStaged();

        float vals[kNumParams];
        for (int i = 0; i < kNumParams; ++i) vals[i] = get(i);
        Settings s = settingsFrom(vals);
        const bool loaded = resyncEdges_.exchange(false, std::memory_order_acq_rel);
        if (loaded || first_) quietUntil_ = sampleClock_ + (uint64_t)(2.0f * fs_);   // as the preset report: no host
                                                                                        // calls while a project loads
        if (loaded || first_ || wasReset)
        {
            for (int i = 0; i < kNumParams; ++i) last_[i] = vals[i];
            patchSeen_ = patchLoaded_ = getInt(kPatch);
            still_ = 0;
            first_ = false;
        }
        auto touched = [&](int i) { return std::fabs(vals[i] - last_[i]) > 0.25f; };

        // ---- the sequencer's mode switch and WRITE mode's REST / TIE (as in 0.1) ----
        const bool sw = s.seqMode != (int)std::lround(last_[kSeqMode]);
        if (sw && s.seqMode == 1) { engine_.allNotesOff(); engine_.clearPattern(); }
        if (sw) engine_.allNotesOff();
        if (s.seqEdit != (last_[kSeqEdit] >= 0.5f)) engine_.allNotesOff();
        engine_.set(s);
        if (s.hold != (last_[kHold] >= 0.5f)) engine_.holdChanged();
        if (s.seqMode == 1)
        {
            if (touched(kSeqRest)) engine_.writeRest();
            if (touched(kSeqTie)) engine_.writeTie();
        }

        // ---- the SEQ page's editor ----
        const int cur = std::clamp(s.seqCursor, 1, kMaxSteps) - 1;
        if (touched(kStepUp)) engine_.stepNudge(cur, 1);
        if (touched(kStepDown)) engine_.stepNudge(cur, -1);
        if (touched(kStepOctUp)) engine_.stepNudge(cur, 12);
        if (touched(kStepOctDown)) engine_.stepNudge(cur, -12);
        if (touched(kStepRest)) engine_.stepRest(cur);
        if (touched(kStepTie)) engine_.stepTie(cur);
        if (touched(kStepIns)) engine_.stepInsert(cur);
        if (touched(kStepDel)) engine_.stepDelete(cur);

        // ---- chord memory: switching CHORD on while holding keys learns them ----
        if (s.chord && last_[kChord] < 0.5f && engine_.learnChord()) chordDirty_ = true;

        // ---- PATCH page: generator, prev / next, the patch knob ----
        if (touched(kGenerate))
        {
            float v[kNumParams];
            std::memcpy(v, vals, sizeof v);
            gen_.s ^= (uint32_t)(sampleClock_ * 2654435761u);
            if (gen_.s == 0) gen_.s = 0x2545F491u;
            const int type = std::clamp(getInt(kGenType), 0, 9);
            generatePatch(type, gen_, v);
            applyPatch(v, false);
            genShown_.store(type, std::memory_order_relaxed);
        }
        if (touched(kPatchPrev) != touched(kPatchNext))
        {
            const int to = stepPatch(getInt(kPatch), touched(kPatchNext) ? 1 : -1);
            if (to != getInt(kPatch)) { setOwn(kPatch, (float)to); patchSeen_ = to; still_ = kSettle; }
        }
        patchWindow(ctx.numFrames);

        for (int i = 0; i < kNumParams; ++i) last_[i] = get(i);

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
        sampleClock_ += (uint64_t)ctx.numFrames;

        // step entry moved on: the cursor follows (the plugin owns that parameter)
        if (engine_.takeEditAdvance() > 0)
        {
            const int next = std::clamp(engine_.lastEditStep() + 2, 1, kMaxSteps);
            setOwn(kSeqStep, (float)next);
            last_[kSeqStep] = (float)next;
        }
        publishPattern();
        moveHead(ctx.numFrames);
        reportSome();
        refreshDisplay(ctx.numFrames);
    }

    // ---- state: parameters (framework) + the sequencer memory + the chord memory ----
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        Pattern p;
        int8_t chord[kStepNotes];
        int chordN = 0;
        readPub(p, chord, chordN);
        const int len = std::clamp(p.len, 0, kMaxSteps);
        out.push_back('J'); out.push_back('S'); out.push_back('Q'); out.push_back(1);   // tag + format version
        out.push_back((uint8_t)len);
        for (int i = 0; i < len; ++i)
        {
            const Step& st = p.steps[i];
            out.push_back((uint8_t)(st.n | (st.tie ? 0x80 : 0)));
            for (int k = 0; k < kStepNotes; ++k) out.push_back(st.notes[k]);
        }
        // 0.3.0: the chord memory (older versions stop reading before it)
        out.push_back('C'); out.push_back('H'); out.push_back('D');
        out.push_back((uint8_t)chordN);
        for (int k = 0; k < chordN; ++k) out.push_back((uint8_t)chord[k]);
    }
    void loadExtraState(const uint8_t* data, size_t size) override
    {
        Pattern p;
        p.len = 0;
        int8_t chord[kStepNotes] = { 0, 4, 7, 0, 0, 0 };
        int chordN = 3;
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
            if (pos + 4 <= size && data[pos] == 'C' && data[pos + 1] == 'H' && data[pos + 2] == 'D')
            {
                const int n = std::min<int>(data[pos + 3], kStepNotes);
                if (n >= 1 && pos + 4 + (size_t)n <= size)
                {
                    chordN = n;
                    for (int k = 0; k < n; ++k) chord[k] = (int8_t)std::min<int>(data[pos + 4 + k], 36);
                }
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
        std::memcpy(stagedChord_, chord, sizeof chord);
        stagedChordN_ = chordN;
        stage_.store(kReady, std::memory_order_release);
        // publish at once too, so a save straight after a load returns what was loaded
        writePub(p, chord, chordN);
        resyncEdges_.store(true, std::memory_order_release);
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        char buf[64];
        const int iv = (int)std::lround(v);
        switch (index)
        {
            case kD2Tune: case kTranspose:
                if (iv == 0) out = "0"; else { std::snprintf(buf, sizeof buf, "%+d st", iv); out = buf; }
                return true;
            case kD2Fine:
                std::snprintf(buf, sizeof buf, "%+.0f ct", (v - 64.0f) / 63.0f * 50.0f); out = buf; return true;
            case kAttack: case kE2Attack:
                return ms(envTimeMs(v, 1.0f, 12.0f), out);
            case kDecay: case kRelease: case kE2Decay: case kE2Release:
                return ms(envTimeMs(v, 3.0f, 11.7f), out);
            case kLfoRate:
                std::snprintf(buf, sizeof buf, "%.2f Hz", (double)(0.06f * std::exp2(v / 127.0f * 8.6f))); out = buf; return true;
            case kLfoDelay:
                if (iv <= 0) { out = "Off"; return true; }
                return ms((v / 127.0f) * (v / 127.0f) * 4000.0f, out);
            case kGlide:
                if (iv <= 0) { out = "Off"; return true; }
                return ms(envTimeMs(v, 4.0f, 9.0f), out);
            case kArpGate: case kSeqGate:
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
            case kD1Pw: case kD2Pw:
                std::snprintf(buf, sizeof buf, "%d %%", (int)std::lround((0.5f - v / 127.0f * 0.45f) * 100.0f)); out = buf; return true;
            case kAsg1Amt: case kAsg2Amt:
                std::snprintf(buf, sizeof buf, "%+d", (int)std::lround((v - 64.0f) / 63.0f * 100.0f)); out = buf; return true;
            case kSeqMode:
            {
                Pattern p; int8_t c[kStepNotes]; int cn = 0;
                readPub(p, c, cn);
                static const char* m[3] = { "OFF", "WRITE", "PLAY" };
                std::snprintf(buf, sizeof buf, "%s %d", m[std::clamp(iv, 0, 2)], p.len); out = buf; return true;
            }
            case kChord: return chordText(iv != 0, out);
            case kPatch: out = patchName(iv); return true;
            case kPatchInfo: out = patchInfo(); return true;
            case kGenType: out = kGenTypes[std::clamp(iv, 0, 9)]; return true;
            case kBrilliance:
                if (iv == 64) out = "FLAT";
                else { std::snprintf(buf, sizeof buf, "%+.1f dB", (iv - 64) / 63.0 * 10.0); out = buf; }
                return true;
            case kSeqStep: return stepText(iv, out);
            case kSeqInfo: return seqInfo(out);
            case kPatchPrev: case kPatchNext: case kGenerate: case kStepUp: case kStepDown: case kStepOctUp: case kStepOctDown:
            case kStepRest: case kStepTie: case kStepIns: case kStepDel:
                out = ""; return true;
            default: break;
        }
        if (index >= kSeqView0 && index <= kSeqView7) return seqCell(index - kSeqView0, out);
        if (index >= kSeqView8 && index <= kSeqView15) return seqCell(index - kSeqView8 + 8, out);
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

    void handleMidi(const mpc::MidiEvent& e)
    {
        if (e.isAllNotesOff()) { engine_.allNotesOff(); return; }
        if (e.isNoteOn()) engine_.noteOn(e.note(), e.velocity());
        else if (e.isNoteOff()) engine_.noteOff(e.note());
        else if (e.isPitchBend()) engine_.pitchBend(e.pitchBend());
        else if (e.isAftertouch()) engine_.pressure(e.data[1]);
        else if (e.isController())
        {
            if (e.controller() == 1) engine_.modWheel(e.controllerValue());
            else if (e.controller() == 64) engine_.holdPedal(e.controllerValue() >= 64);
            else engine_.controller(e.controller(), e.controllerValue());
        }
    }

    // ---- writing our own parameters (audio thread; see the header) ----
    void setOwn(int i, float plain)
    {
        set(i, plain);
        if (!report_[i]) { report_[i] = true; ++reportCount_; }
    }
    void reportSome()
    {
        if (reportCount_ == 0) return;
        int done = 0;
        for (int i = 0; i < kNumParams && done < kPerBlock; ++i)
            if (report_[i]) { report_[i] = false; --reportCount_; ++done; notifyHostParameterChanged(i); }
        if (reportCount_ == 0) requestDisplayUpdate();
    }
    // Sets every tone parameter that differs. includeVolume: factory programs level themselves, imports do not.
    void applyPatch(const float* v, bool includeVolume)
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            if (groupOf(i) != Group::Tone || (i == kVolume && !includeVolume)) continue;
            if (std::fabs(get(i) - v[i]) > 1e-3f) setOwn(i, v[i]);
        }
    }
    const float* patchValues(int idx) const
    {
        if (idx >= 0 && idx < (int)factory_.size()) return factory_[(size_t)idx].data();
        const int k = idx - kFactorySlots;
        if (k >= 0 && k < (int)imports_.size()) return imports_[(size_t)k].v.data();
        return nullptr;
    }
    int stepPatch(int from, int dir) const
    {
        for (int k = 1; k <= 512; ++k)
        {
            const int i = ((from + dir * k) % 512 + 512) % 512;
            if (patchValues(i)) return i;
        }
        return from;
    }
    void patchWindow(int frames)
    {
        const int want = getInt(kPatch);
        if (want != patchSeen_) { patchSeen_ = want; still_ = 0; return; }
        if (want == patchLoaded_) return;
        still_ += frames;
        if (still_ < kSettle) return;
        patchLoaded_ = want;
        const float* v = patchValues(want);
        if (!v) return;                                 // an empty slot: nothing to load
        bool same = true;                               // a pick in the PRESET menu has already set (and reports) them
        for (int i = 0; i < kNumParams && same; ++i)
            if (groupOf(i) == Group::Tone && i != kVolume) same = std::fabs(get(i) - v[i]) < 0.02f;
        genShown_.store(-1, std::memory_order_relaxed);
        if (!same) applyPatch(v, want < kFactorySlots);
    }

    // ---- display texts (UI thread; they read only published state) ----
    std::string patchName(int idx) const
    {
        char buf[48];
        if (idx >= 0 && idx < (int)factory_.size()) { std::snprintf(buf, sizeof buf, "%02d %s", idx + 1, presets()[(size_t)idx].name); }
        else if (idx - kFactorySlots >= 0 && idx - kFactorySlots < (int)imports_.size())
            std::snprintf(buf, sizeof buf, "%s", imports_[(size_t)(idx - kFactorySlots)].name.c_str());
        else std::snprintf(buf, sizeof buf, "-- empty --");
        std::string s = buf;
        if (s.size() > 30) s.resize(30);
        return s;
    }
    std::string patchInfo() const
    {
        char buf[64];
        const int g = genShown_.load(std::memory_order_relaxed);
        const int idx = getInt(kPatch);
        if (g >= 0) std::snprintf(buf, sizeof buf, "GENERATED: %s", kGenTypes[std::clamp(g, 0, 9)]);
        else if (idx - kFactorySlots >= 0 && idx - kFactorySlots < (int)imports_.size())
            std::snprintf(buf, sizeof buf, "JX-3P %s", imports_[(size_t)(idx - kFactorySlots)].source.c_str());
        else if (imports_.empty()) std::snprintf(buf, sizeof buf, "%d FACTORY / NO JX-3P BANKS", (int)factory_.size());
        else std::snprintf(buf, sizeof buf, "%d FACTORY + %d JX-3P", (int)factory_.size(), (int)imports_.size());
        std::string s = buf;
        if (s.size() > 31) s.resize(31);
        return s;
    }
    bool chordText(bool on, std::string& out) const
    {
        Pattern p; int8_t c[kStepNotes]; int cn = 0;
        readPub(p, c, cn);
        out = on ? "ON " : "OFF ";
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int k = 0; k < cn; ++k) { out += names[((int)c[k]) % 12]; if (k + 1 < cn) out += ' '; }
        return true;
    }
    static void stepNotes(const Step& st, std::string& out)
    {
        char nb[8];
        if (st.tie) { out += "tie ~"; return; }
        if (st.n == 0) { out += "rest"; return; }
        int notes[kStepNotes];
        for (int k = 0; k < st.n; ++k) notes[k] = st.notes[k];
        std::sort(notes, notes + st.n);
        for (int k = 0; k < st.n; ++k) { if (k) out += ' '; out += noteName(notes[k], nb, sizeof nb); }
    }
    bool stepText(int cursor, std::string& out) const
    {
        Pattern p; int8_t c[kStepNotes]; int cn = 0;
        readPub(p, c, cn);
        char buf[40];
        if (cursor > p.len) std::snprintf(buf, sizeof buf, "%d new", cursor);
        else std::snprintf(buf, sizeof buf, "%d / %d", cursor, p.len);
        out = buf;
        return true;
    }
    // The read-out left of the strip: the cursor's step and every note in it.
    bool seqInfo(std::string& out) const
    {
        Pattern p; int8_t c[kStepNotes]; int cn = 0;
        readPub(p, c, cn);
        const int i = std::clamp(getInt(kSeqStep), 1, kMaxSteps) - 1;
        char buf[16];
        std::snprintf(buf, sizeof buf, "%03d  ", i + 1);
        out = buf;
        if (i < p.len) stepNotes(p.steps[i], out); else out += "empty";
        return true;
    }
    // One cell over the strip of sixteen: its lowest note and how many more ("C4+2"), a rest, a tie, or a dot past the end.
    bool seqCell(int k, std::string& out) const
    {
        Pattern p; int8_t c[kStepNotes]; int cn = 0;
        readPub(p, c, cn);
        const int i = (std::clamp(getInt(kSeqStep), 1, kMaxSteps) - 1) / 16 * 16 + k;
        out.clear();
        if (i >= p.len) { out = "."; return true; }
        const Step& st = p.steps[i];
        if (st.tie) { out = "~"; return true; }
        if (st.n == 0) { out = "-"; return true; }
        int low = st.notes[0];
        for (int n = 1; n < st.n; ++n) low = std::min(low, (int)st.notes[n]);
        char nb[8];
        out = noteName(low, nb, sizeof nb);
        if (st.n > 1) { out += '+'; out += (char)('0' + st.n - 1); }
        return true;
    }
    // The running lamp on the strip. A plain parameter report: it moves one picture, where a display update would
    // rebuild the page on every step. At most ten a second, and none while a project loads.
    void moveHead(int frames)
    {
        sinceHead_ += frames;
        const int play = engine_.seqPlayStep(), page = (std::clamp(getInt(kSeqStep), 1, kMaxSteps) - 1) / 16;
        const int head = (play >= 0 && play / 16 == page) ? play % 16 + 1 : 0;
        if (head == getInt(kSeqHead) || sinceHead_ < (int)(0.1f * fs_) || sampleClock_ < quietUntil_) return;
        sinceHead_ = 0;
        set(kSeqHead, (float)head);
        notifyHostParameterChanged(kSeqHead);
    }
    void refreshDisplay(int frames)
    {
        const uint64_t sig = (uint64_t)engine_.patternVersion() * 1000003u + (uint64_t)(getInt(kSeqStep) * 131)
                             + (uint64_t)(getInt(kSeqMode) * 17 + (getBool(kSeqEdit) ? 5 : 0) + getInt(kSeqRate) * 3)
                             + (uint64_t)((genShown_.load(std::memory_order_relaxed) + 2) * 104729)
                             + (uint64_t)getInt(kPatch) * 6700417u + (chordDirty_ ? 1 : 0);
        sinceRefresh_ += frames;
        if (sig != shownSig_) { shownSig_ = sig; refreshWanted_ = true; }
        if (refreshWanted_ && sinceRefresh_ >= (int)(0.12f * fs_) && sampleClock_ >= quietUntil_)   // <= 8 a second
        {
            refreshWanted_ = false; chordDirty_ = false; sinceRefresh_ = 0;
            requestDisplayUpdate();
        }
    }

    // ---- sequencer memory hand-over ----
    enum { kIdle = 0, kWriting = 1, kReady = 2, kReading = 3 };
    void takeStaged()
    {
        int ready = kReady;
        if (stage_.compare_exchange_strong(ready, kReading, std::memory_order_acq_rel))
        {
            engine_.allNotesOff();
            engine_.setPattern(staged_);
            engine_.setChord(stagedChord_, stagedChordN_);
            stage_.store(kIdle, std::memory_order_release);
        }
    }
    void publishPattern()
    {
        const uint32_t v = engine_.patternVersion();
        if (v == pubFor_ && !chordDirty_) return;
        pubFor_ = v;
        int8_t chord[kStepNotes];
        const int n = engine_.chordSize();
        for (int k = 0; k < n; ++k) chord[k] = (int8_t)engine_.chordOffset(k);
        writePub(engine_.pattern(), chord, n);
    }
    void writePub(const Pattern& p, const int8_t* chord, int chordN)
    {
        // seqlock writer. Two writers never overlap in practice (the audio thread, or a load that has no block
        // running alongside it on the MPC); the odd count makes a concurrent reader retry rather than see a torn copy.
        seqVersion_.fetch_add(1, std::memory_order_acq_rel);
        std::memcpy(&pub_, &p, sizeof p);
        std::memcpy(pubChord_, chord, sizeof(int8_t) * (size_t)std::clamp(chordN, 0, kStepNotes));
        pubChordN_ = std::clamp(chordN, 0, kStepNotes);
        seqVersion_.fetch_add(1, std::memory_order_release);
    }
    void readPub(Pattern& p, int8_t* chord, int& chordN) const
    {
        for (;;)
        {
            const uint32_t v0 = seqVersion_.load(std::memory_order_acquire);
            if (v0 & 1u) { std::this_thread::yield(); continue; }
            std::memcpy(&p, &pub_, sizeof p);
            std::memcpy(chord, pubChord_, sizeof pubChord_);
            chordN = pubChordN_;
            std::atomic_thread_fence(std::memory_order_acquire);
            if (seqVersion_.load(std::memory_order_relaxed) == v0) break;
        }
        p.len = std::clamp(p.len, 0, kMaxSteps);
        chordN = std::clamp(chordN, 0, kStepNotes);
    }

    Engine engine_;
    float scratch_[8192] = {};
    float fs_ = 44100.0f;
    std::atomic<double> pendingFs_{ 44100.0 };
    std::atomic<bool> resetPending_{ false }, resyncEdges_{ false };
    bool first_ = true;
    float last_[kNumParams] = {};
    // patches
    std::vector<std::vector<float>> factory_;
    std::vector<ImportedPatch> imports_;
    int importFiles_ = 0;
    int patchSeen_ = 0, patchLoaded_ = 0, still_ = 0;
    GenRng gen_;
    std::atomic<int> genShown_{ -1 };
    uint64_t sampleClock_ = 0, quietUntil_ = 0;
    // host reports of our own writes
    bool report_[kNumParams] = {};
    int reportCount_ = 0;
    // display
    int sinceHead_ = 0;
    uint64_t shownSig_ = 0;
    bool refreshWanted_ = false, chordDirty_ = false;
    int sinceRefresh_ = 0;
    // sequencer + chord memory hand-over
    uint32_t pubFor_ = 0;
    Pattern staged_, pub_;
    int8_t stagedChord_[kStepNotes] = { 0, 4, 7, 0, 0, 0 }, pubChord_[kStepNotes] = { 0, 4, 7, 0, 0, 0 };
    int stagedChordN_ = 3, pubChordN_ = 3;
    std::atomic<int> stage_{ kIdle };
    mutable std::atomic<uint32_t> seqVersion_{ 0 };
};

GC_PLUGIN_ENTRY(Juicez)

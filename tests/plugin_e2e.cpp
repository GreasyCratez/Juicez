// End-to-end check of the REAL Juicez library, driven through the VST2 interface the way the MPC drives it:
//   * parameter layout, names and value texts, the preset list,
//   * notes make sound, all-notes-off stops them,
//   * a preset picked from the host's PRESET menu changes the sound AND reports every parameter back to the host
//     (audioMasterAutomate for each, then one audioMasterUpdateDisplay), so the MPC's knobs follow the preset,
//   * no report for the pick the MPC makes by itself in the 2 s after opening, or after a project loads,
//   * a project saves and restores every parameter and the step sequencer's pattern.
//   g++ -std=c++17 -O2 -I<sdk>/framework -Isrc tests/plugin_e2e.cpp -ldl -lpthread -o plugin_e2e
//   ./plugin_e2e build/native/juicez.so
//
// SPDX-License-Identifier: MIT
#include "mpc_vst2_abi.h"
#include "juicez_params.h"
#include "juicez_presets.h"

#include <dlfcn.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace jcz;

static std::atomic<int> automates{0}, updates{0};
static std::vector<int> seen(kNumParams, 0);

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32 index, VstIntPtr, void*, float)
{
    if (op == audioMasterAutomate && index >= 0 && index < kNumParams) { ++automates; ++seen[index]; }
    if (op == audioMasterUpdateDisplay) ++updates;
    return op == audioMasterVersion ? 2400 : 0;
}

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++fails; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static void settle(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

typedef AEffect* (*Main)(audioMasterCallback);
static Main entryFn = nullptr;
static AEffect* e = nullptr;
static std::vector<float> bufL(256), bufR(256);

static void sendMidi(const std::vector<std::vector<uint8_t>>& midi)
{
    static VstMidiEvent ev[16];
    static struct { VstInt32 numEvents; VstIntPtr reserved; VstEvent* events[16]; } list;
    list.numEvents = (VstInt32)std::min<size_t>(midi.size(), 16);
    for (int i = 0; i < list.numEvents; ++i)
    {
        std::memset(&ev[i], 0, sizeof(ev[i]));
        ev[i].type = kVstMidiType; ev[i].byteSize = sizeof(VstMidiEvent);
        for (size_t k = 0; k < 3; ++k) ev[i].midiData[k] = (char)midi[i][k];
        list.events[i] = (VstEvent*)&ev[i];
    }
    e->dispatcher(e, effProcessEvents, 0, 0, &list, 0);
}
static float blocks(int n, const std::vector<std::vector<uint8_t>>& midi = {})
{
    float pk = 0.0f;
    for (int b = 0; b < n; ++b)
    {
        sendMidi(b == 0 ? midi : std::vector<std::vector<uint8_t>>{});
        float* out[2] = { bufL.data(), bufR.data() };
        e->processReplacing(e, out, out, 256);
        for (int i = 0; i < 256; ++i) pk = std::max(pk, std::max(std::fabs(bufL[i]), std::fabs(bufR[i])));
    }
    return pk;
}

static std::string display(int i) { char buf[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, buf, 0); return buf; }
static std::string pname(int i) { char buf[256] = {}; e->dispatcher(e, effGetParamName, i, 0, buf, 0); return buf; }
static float normOf(int i, float v) { const ParamDef& d = kDefs[i]; return d.hi == d.lo ? 0.0f : (v - d.lo) / (float)(d.hi - d.lo); }
static float plainOf(int i) { const ParamDef& d = kDefs[i]; return d.lo + e->getParameter(e, i) * (float)(d.hi - d.lo); }
static void setp(int i, float v) { e->setParameter(e, i, normOf(i, v)); }

static AEffect* openOne()
{
    AEffect* a = entryFn(host);
    a->dispatcher(a, effOpen, 0, 0, nullptr, 0);
    a->dispatcher(a, effSetSampleRate, 0, 0, nullptr, 44100.0f);
    a->dispatcher(a, effSetBlockSize, 0, 256, nullptr, 0);
    a->dispatcher(a, effMainsChanged, 0, 1, nullptr, 0);
    return a;
}
static void closeOne(AEffect* a) { a->dispatcher(a, effMainsChanged, 0, 0, nullptr, 0); a->dispatcher(a, effClose, 0, 0, nullptr, 0); }

static std::vector<uint8_t> saveChunk()
{
    void* p = nullptr;
    const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
    return n > 0 && p ? std::vector<uint8_t>((uint8_t*)p, (uint8_t*)p + n) : std::vector<uint8_t>();
}

static int findPreset(const char* name)
{
    for (size_t i = 0; i < presets().size(); ++i) if (std::strcmp(presets()[i].name, name) == 0) return (int)i;
    return -1;
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: plugin_e2e <juicez.so>\n"); return 2; }
    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { std::printf("dlopen: %s\n", dlerror()); return 2; }
    entryFn = (Main)dlsym(lib, "VSTPluginMain");
    CHECK(entryFn != nullptr, "VSTPluginMain exported");
    if (!entryFn) return 1;

    // ---- layout ----
    e = openOne();
    CHECK(e->numParams == kNumParams, "parameter count %d (want %d)", e->numParams, kNumParams);
    CHECK(e->numPrograms == (int)presets().size(), "%d programs (want %d)", e->numPrograms, (int)presets().size());
    CHECK(e->numOutputs == 2 && e->numInputs == 0, "0 in / 2 out (%d/%d)", e->numInputs, e->numOutputs);
    for (int i = 0; i < kNumParams; ++i) CHECK(pname(i) == kDefs[i].name, "param %d name '%s'", i, pname(i).c_str());
    for (int i = 0; i < (int)presets().size(); ++i)
    {
        char nm[64] = {};
        e->dispatcher(e, effGetProgramNameIndexed, i, 0, nm, 0);
        CHECK(std::string(nm) == presets()[i].name, "program %d name '%s'", i, nm);
    }
    CHECK(display(kD1Range) == "8'" && display(kXMod) == "Off" && display(kD2Tune) == "0", "value texts: '%s' '%s' '%s'",
          display(kD1Range).c_str(), display(kXMod).c_str(), display(kD2Tune).c_str());
    setp(kCutoff, 127);
    CHECK(display(kCutoff).find("kHz") != std::string::npos, "cutoff reads in kHz at the top ('%s')", display(kCutoff).c_str());

    // ---- sound ----
    const float pk = blocks(40, { { 0x90, 60, 100 }, { 0x90, 64, 100 }, { 0x90, 67, 100 } });
    CHECK(pk > 0.02f && pk < 1.0f, "a chord sounds (peak %g)", pk);
    blocks(2, { { 0xB0, 123, 0 } });
    blocks(40);                                            // the release tail
    const float after = blocks(100);
    CHECK(after < 1e-3f, "all-notes-off silences it (%g)", after);

    // ---- the MPC's own pick right after opening: no report ----
    automates = 0; updates = 0;
    e->dispatcher(e, effSetProgram, 0, 0, nullptr, 0);
    blocks(20);
    CHECK(automates == 0 && updates == 0, "no report for the start-up pick (%d automates, %d updates)", automates.load(), updates.load());

    // ---- a preset picked by the user: the knobs follow ----
    settle(2100);
    const int brass = findPreset("Pulp Brass");
    CHECK(brass > 0, "Pulp Brass is in the list");
    automates = 0; updates = 0; std::fill(seen.begin(), seen.end(), 0);
    e->dispatcher(e, effSetProgram, 0, brass, nullptr, 0);
    blocks(10);
    const std::vector<float> want = presetValues(presets()[brass]);
    bool same = true;
    for (int i = 0; i < kNumParams; ++i) same &= std::fabs(plainOf(i) - want[i]) < 0.51f;
    CHECK(same, "the preset's values are loaded");
    int missing = 0; for (int i = 0; i < kNumParams; ++i) missing += seen[i] ? 0 : 1;
    CHECK(missing == 0, "every parameter reported to the host after the pick (%d missing, %d automates)", missing, automates.load());
    CHECK(updates == 1, "one display update after the pick (%d)", updates.load());
    automates = 0; blocks(20);
    CHECK(automates == 0, "the report stops once done (%d more)", automates.load());

    // ---- a host write is never echoed back (Q-Links would fight it) ----
    automates = 0; setp(kCutoff, 40); blocks(10);
    CHECK(automates == 0, "a knob turn by the host is not echoed (%d)", automates.load());

    // ---- project state with a sequencer pattern ----
    setp(kSeqMode, 1);                                     // Write: entering it starts an empty pattern
    blocks(2);
    blocks(4, { { 0x90, 60, 100 }, { 0x90, 63, 100 } });   // a chord: step 1
    blocks(4, { { 0x80, 60, 0 }, { 0x80, 63, 0 } });
    blocks(2, { { 0x90, 67, 100 } });                      // step 2
    blocks(2, { { 0x80, 67, 0 } });
    setp(kSeqRest, 1); blocks(2); setp(kSeqRest, 0); blocks(2);   // step 3: rest
    setp(kSeqMode, 2); setp(kD2Tune, 5); setp(kReso, 0);
    blocks(2);
    const std::vector<uint8_t> saved = saveChunk();
    CHECK(saved.size() > 100, "state chunk (%zu bytes)", saved.size());
    closeOne(e);

    e = openOne();
    automates = 0; updates = 0;
    e->dispatcher(e, effSetChunk, 0, (VstIntPtr)saved.size(), (void*)saved.data(), 0);
    blocks(4);
    CHECK(std::lround(plainOf(kSeqMode)) == 2 && std::lround(plainOf(kD2Tune)) == 5 && std::lround(plainOf(kCutoff)) == 40,
          "parameters restored (seq %g, tune %g, cutoff %g)", plainOf(kSeqMode), plainOf(kD2Tune), plainOf(kCutoff));
    const std::vector<uint8_t> again = saveChunk();
    CHECK(again == saved, "restored state saves byte-identical (%zu vs %zu bytes)", again.size(), saved.size());
    const float seqPk = blocks(80, { { 0x90, 60, 100 } });   // the saved pattern plays from one key
    CHECK(seqPk > 0.01f, "the restored pattern plays (peak %g)", seqPk);
    blocks(2, { { 0x80, 60, 0 } });
    e->dispatcher(e, effSetProgram, 0, 0, nullptr, 0);   // the MPC may pick program 0 while a project loads
    blocks(10);
    CHECK(automates == 0 && updates == 0, "no report while a project loads (%d, %d)", automates.load(), updates.load());
    closeOne(e);

    std::printf("plugin_e2e: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}

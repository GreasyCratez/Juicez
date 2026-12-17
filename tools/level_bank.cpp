// Level report for the Juicez factory programs (used by tools/factory_bank.py --level): renders a short phrase per
// program and prints its short-term loudness (loudest 400 ms) and peak, in dBFS.
#include "juicez_engine.h"
#include "juicez_presets.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace jcz;

int main()
{
    const int fs = 44100;
    const int chords[2][3] = { { 48, 55, 64 }, { 45, 52, 60 } };
    const int bass[4] = { 36, 43, 36, 41 };
    int idx = 0;
    for (const auto& p : presets())
    {
        Engine e; e.prepare((float)fs);
        const std::vector<float> pv = presetValues(p);
        Settings s = settingsFrom(pv.data()); s.hold = false; s.seqMode = 0;
        e.set(s); e.setTransport(false, 0.0, 110.0);
        std::vector<float> L, R;
        auto run = [&](double secs) {
            const int n = (int)(secs * fs);
            const size_t at = L.size(); L.resize(at + n); R.resize(at + n);
            for (int i = 0; i < n; i += 128) e.render(&L[at + i], &R[at + i], std::min(128, n - i));
        };
        const bool mono = s.voiceMode != 0;
        const bool lead = !(std::strstr(p.name, "Bass") || std::strstr(p.name, "Sub") || std::strstr(p.name, "Glide"));   // solo programs that are not basses play two octaves up;
        if (mono)
            for (int k = 0; k < 4; ++k) { int n = bass[k] + (lead ? 24 : 0); e.noteOn(n, 100); run(0.45); e.noteOff(n); run(0.05); }
        else
            for (const auto& c : chords) { for (int k : c) e.noteOn(k, 100); run(2.0); for (int k : c) e.noteOff(k); run(0.1); }
        // loudest 400 ms window (short-term), so plucks and pads compare by what the ear hears
        float pk = 0; double best = 0; const size_t W = (size_t)(0.4 * fs);
        for (size_t i = 0; i < L.size(); ++i) pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
        for (size_t a = 0; a + W <= L.size(); a += W / 4)
        {
            double sum = 0;
            for (size_t i = a; i < a + W; ++i) sum += 0.5 * ((double)L[i] * L[i] + (double)R[i] * R[i]);
            best = std::max(best, sum / W);
        }
        const float rms = 10.0f * std::log10((float)best + 1e-12f);
        const float pkDb = 20.0f * std::log10(pk + 1e-9f);
        std::printf("%2d %s  st %.2f  peak %.2f\n", idx++, p.name, rms, pkDb);
    }
    return 0;
}

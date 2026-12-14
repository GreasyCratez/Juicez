// render_demos.cpp - renders a short phrase with every Juicez program to 16-bit stereo WAVs, for listening.
//   zig c++ -std=c++17 -O2 -Isrc tools/render_demos.cpp -o build/render_demos && build/render_demos build/demos
// SPDX-License-Identifier: MIT
#include "juicez_engine.h"
#include "juicez_presets.h"

#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

using namespace jcz;

static Settings settingsOf(const std::vector<float>& v)
{
    Settings s;
    s.volume = v[kVolume]; s.d1Range = (int)v[kD1Range]; s.d1Wave = (int)v[kD1Wave]; s.d2Range = (int)v[kD2Range];
    s.d2Wave = (int)v[kD2Wave]; s.xmod = (int)v[kXMod]; s.d2Tune = (int)v[kD2Tune]; s.d2Fine = v[kD2Fine];
    s.dcoLfo = v[kDcoLfo]; s.dcoEnv = v[kDcoEnv]; s.dcoEnvPol = (int)v[kDcoEnvPol]; s.dcoModTo = (int)v[kDcoModTo];
    s.mix = v[kMix]; s.hpf = (int)v[kHpf]; s.cutoff = v[kCutoff]; s.reso = v[kReso]; s.vcfEnv = v[kVcfEnv];
    s.vcfEnvPol = (int)v[kVcfEnvPol]; s.vcfLfo = v[kVcfLfo]; s.keyFollow = v[kKeyFollow]; s.vcaMode = (int)v[kVcaMode];
    s.vcaLevel = v[kVcaLevel]; s.attack = v[kAttack]; s.decay = v[kDecay]; s.sustain = v[kSustain]; s.release = v[kRelease];
    s.lfoWave = (int)v[kLfoWave]; s.lfoDelay = v[kLfoDelay]; s.lfoRate = v[kLfoRate]; s.chorus = v[kChorus] >= 0.5f;
    s.bendRange = (int)v[kBendRange]; s.modWheelDepth = v[kModWheel]; s.hold = false; s.transpose = (int)v[kTranspose];
    s.voiceMode = (int)v[kVoiceMode]; s.glide = v[kGlide]; s.uniDetune = v[kUniDetune]; s.drift = v[kDrift];
    s.velocity = v[kVelocity]; s.arp = (int)v[kArp]; s.arpRate = (int)v[kArpRate]; s.arpOct = (int)v[kArpOct];
    s.arpGate = v[kArpGate]; s.seqMode = 0; s.seqRate = (int)v[kSeqRate];
    return s;
}

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int fs)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t n = (uint32_t)L.size(), data = n * 4, riff = 36 + data, sr = (uint32_t)fs, br = sr * 4, fmtLen = 16;
    const uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmtLen, 4, 1, f); std::fwrite(&pcm, 2, 1, f); std::fwrite(&ch, 2, 1, f); std::fwrite(&sr, 4, 1, f);
    std::fwrite(&br, 4, 1, f); std::fwrite(&align, 2, 1, f); std::fwrite(&bits, 2, 1, f);
    std::fwrite("data", 1, 4, f); std::fwrite(&data, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
    {
        const int16_t a = (int16_t)std::lround(std::clamp(L[i], -1.0f, 1.0f) * 32767.0f);
        const int16_t b = (int16_t)std::lround(std::clamp(R[i], -1.0f, 1.0f) * 32767.0f);
        std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
}

int main(int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : "build/demos";
    const int fs = 44100;
    // a two-bar phrase at 100 BPM: four chords (or a bass line for the one-voice programs)
    const int chords[4][4] = { { 45, 52, 60, 64 }, { 41, 48, 57, 64 }, { 43, 50, 59, 62 }, { 40, 47, 55, 64 } };
    const int bass[8] = { 33, 33, 45, 33, 29, 41, 31, 43 };
    int idx = 0;
    for (const auto& p : presets())
    {
        Engine e; e.prepare((float)fs);
        const Settings s = settingsOf(presetValues(p));
        e.set(s); e.setTransport(false, 0.0, 100.0);
        std::vector<float> L, R;
        auto run = [&](double secs) {
            const int n = (int)(secs * fs);
            const size_t at = L.size(); L.resize(at + n); R.resize(at + n);
            for (int i = 0; i < n; i += 128) e.render(&L[at + i], &R[at + i], std::min(128, n - i));
        };
        const bool mono = s.voiceMode != 0;
        if (mono)
            for (int k = 0; k < 8; ++k) { e.noteOn(bass[k], 100); run(0.25); e.noteOff(bass[k]); run(0.05); }
        else
            for (const auto& c : chords)
            {
                for (int k : c) e.noteOn(k + (s.arp ? 12 : 0), 96);
                run(1.1);
                for (int k : c) e.noteOff(k + (s.arp ? 12 : 0));
                run(0.1);
            }
        run(2.0);
        char name[128];
        std::snprintf(name, sizeof name, "%s/%02d %s.wav", out.c_str(), idx++, p.name);
        writeWav(name, L, R, fs);
    }
    std::printf("wrote %d demos to %s\n", idx, out.c_str());
    return 0;
}

// juicez_jx3p.h - reads JX-3P patch banks into Juicez patches: SysEx banks, raw tape records and tape-dump WAVs.
//
// SPDX-License-Identifier: MIT. All code written for this project from public descriptions of the formats; no data
// from the original instrument is included.
//
// NOT realtime: everything here allocates and reads files. The plugin calls loadPatchFolder() once, in its constructor,
// and the audio thread only reads the finished list.
//
// The tone record (21 bytes, the PG-200 parameter set). It is bytes 4..24 of the instrument's 26-byte tape record
// (byte 0 = type, 1..3 = bank / number, 25 = checksum), described by the Phaysis tape-dump decoder notes:
//   t[0]  bits 0-1 DCO-1 range (16' 8' 4')   bits 2-3 DCO-1 wave (saw pulse square)
//         bits 4-5 DCO-2 range                bits 6-7 DCO-2 wave (saw pulse square noise)
//   t[1]  bits 0-1 cross mod (off sync metal) bit 2 VCF env polarity (0 = -, 1 = +)  bit 3 VCA mode (0 = gate, 1 = env)
//         bit 4 DCO-2 ENV  bit 5 DCO-2 LFO   bit 6 DCO-1 ENV  bit 7 DCO-1 LFO
//   t[2]  bits 0-1 LFO wave (sine square random fast-random)  bit 2 DCO env polarity (0 = -, 1 = +)  bit 3 chorus
//   t[3..20]  8-bit sliders: DCO-2 fine, DCO-2 tune, DCO env, DCO LFO, source mix, HPF, resonance, cutoff, VCF env,
//             VCF LFO, pitch follow, VCA level, LFO rate, LFO delay, attack, decay, sustain, release
//
// SysEx: the stock instrument has none. The Tauntek MIDI firmware dumps the user patches as one 1351-byte message
// (7 bytes of framing + 32 tones x 42 bytes: each tone byte split into two 4-bit nibbles); an MKS-30 dump holds 64.
// The reader does not trust a fixed header: it tries every header length and both nibble orders, and keeps the reading
// whose tones are all valid (2-bit fields in range, unused bits clear). It also reads a plain layout for hand-made
// banks (F0 7D "J3P" 01, nibble tones low nibble first, F7), raw tone files (21 bytes each) and raw tape records (26).
//
// Tape WAV: the instrument saves patches as audio. One cycle per bit, about 882 Hz for a 1 and 3675 Hz for a 0;
// bytes are UART frames (start 0, 8 data bits LSB first, 2 stop 1s); each 26-byte record is sent twice. The reader
// measures each cycle between rising zero crossings, frames the bytes and keeps every record whose checksum holds.
#pragma once

#include "juicez_params.h"

#include "dsp/wav.h"
#include "mpc_resources.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <dirent.h>
#endif

namespace jcz {

using Tone = std::array<uint8_t, 21>;

struct ImportedPatch
{
    std::string name;       // shown on the PATCH page, e.g. "C-11 mybank"
    std::string source;     // the file it came from
    std::array<float, kNumParams> v{};
};

// ---- tone <-> Juicez values ------------------------------------------------------------------------------------------
inline bool toneValid(const Tone& t)
{
    return (t[0] & 3) < 3 && ((t[0] >> 2) & 3) < 3 && ((t[0] >> 4) & 3) < 3 && (t[1] & 3) < 3 && (t[2] & 0xF0) == 0;
}

// The 21 tone bytes -> plain values for every parameter. Parameters the original does not have take their defaults
// (so an imported patch sounds like the stock instrument: fixed pulse width, no ENV-2, no glide or unison).
inline void toneToValues(const Tone& t, float* v)
{
    for (int i = 0; i < kNumParams; ++i) v[i] = (float)kDefs[i].def;
    auto k = [](uint8_t b) { return (float)(b >> 1); };          // 0..255 slider -> 0..127 knob
    v[kD1Range] = (float)(t[0] & 3);
    v[kD1Wave] = (float)((t[0] >> 2) & 3);
    v[kD2Range] = (float)((t[0] >> 4) & 3);
    v[kD2Wave] = (float)((t[0] >> 6) & 3);
    v[kXMod] = (float)std::min(2, t[1] & 3);
    v[kVcfEnvPol] = (t[1] & 0x04) ? 0.0f : 1.0f;                // ours: 0 = +, 1 = -
    v[kVcaMode] = (t[1] & 0x08) ? 0.0f : 1.0f;                  // ours: 0 = ENV, 1 = GATE
    v[kD2Env] = (t[1] & 0x10) ? 1.0f : 0.0f;
    v[kD2Lfo] = (t[1] & 0x20) ? 1.0f : 0.0f;
    v[kD1Env] = (t[1] & 0x40) ? 1.0f : 0.0f;
    v[kD1Lfo] = (t[1] & 0x80) ? 1.0f : 0.0f;
    v[kDcoModTo] = 0.0f;                                         // the four switches say it all
    v[kLfoWave] = (float)std::min(2, t[2] & 3);                  // fast random plays as random
    v[kDcoEnvPol] = (t[2] & 0x04) ? 0.0f : 1.0f;
    v[kChorus] = (t[2] & 0x08) ? 1.0f : 0.0f;
    v[kD2Fine] = k(t[3]);
    v[kD2Tune] = (float)std::clamp((int)std::lround(t[4] / 255.0 * 24.0) - 12, -12, 12);
    v[kDcoEnv] = k(t[5]);
    v[kDcoLfo] = k(t[6]);
    v[kMix] = k(t[7]);
    v[kHpf] = (float)(t[8] >> 6);
    v[kReso] = k(t[9]);
    v[kCutoff] = k(t[10]);
    v[kVcfEnv] = k(t[11]);
    v[kVcfLfo] = k(t[12]);
    v[kKeyFollow] = k(t[13]);
    v[kVcaLevel] = k(t[14]);
    v[kLfoRate] = k(t[15]);
    v[kLfoDelay] = k(t[16]);
    v[kAttack] = k(t[17]);
    v[kDecay] = k(t[18]);
    v[kSustain] = k(t[19]);
    v[kRelease] = k(t[20]);
    v[kVelocity] = 0.0f;                                         // the stock instrument has no velocity
}

// The other way (Juicez -> JX-3P tone), for tests and for exporting a patch to an instrument.
inline Tone valuesToTone(const float* v)
{
    auto I = [v](int i) { return (int)std::lround(v[i]); };
    auto s8 = [v](int i) { return (uint8_t)std::clamp((int)std::lround(v[i] * 2.0f), 0, 255); };
    const bool both = I(kDcoModTo) == 0;
    Tone t{};
    t[0] = (uint8_t)((I(kD1Range) & 3) | ((I(kD1Wave) & 3) << 2) | ((I(kD2Range) & 3) << 4) | ((I(kD2Wave) & 3) << 6));
    t[1] = (uint8_t)((I(kXMod) & 3) | (I(kVcfEnvPol) ? 0 : 0x04) | (I(kVcaMode) ? 0 : 0x08) | (I(kD2Env) ? 0x10 : 0)
                     | (I(kD2Lfo) ? 0x20 : 0) | (I(kD1Env) && both ? 0x40 : 0) | (I(kD1Lfo) && both ? 0x80 : 0));
    t[2] = (uint8_t)((I(kLfoWave) & 3) | (I(kDcoEnvPol) ? 0 : 0x04) | (I(kChorus) ? 0x08 : 0));
    t[3] = s8(kD2Fine);
    t[4] = (uint8_t)std::clamp((int)std::lround((I(kD2Tune) + 12) / 24.0 * 255.0), 0, 255);
    t[5] = s8(kDcoEnv); t[6] = s8(kDcoLfo); t[7] = s8(kMix);
    t[8] = (uint8_t)(std::clamp(I(kHpf), 0, 3) * 64 + 32);
    t[9] = s8(kReso); t[10] = s8(kCutoff); t[11] = s8(kVcfEnv); t[12] = s8(kVcfLfo); t[13] = s8(kKeyFollow);
    t[14] = s8(kVcaLevel); t[15] = s8(kLfoRate); t[16] = s8(kLfoDelay);
    t[17] = s8(kAttack); t[18] = s8(kDecay); t[19] = s8(kSustain); t[20] = s8(kRelease);
    return t;
}

// ---- SysEx and raw files -----------------------------------------------------------------------------------------------
namespace detail {

inline bool tapeRecordOk(const uint8_t* r)
{
    unsigned sum = 0;
    for (int i = 0; i < 25; ++i) sum += r[i];
    return (sum & 0xFF) == r[25] && (r[0] >> 6) == 2;
}

// Read n tones of `per` nibble bytes (42 = tone, 52 = whole tape record) from d; false if any is invalid.
inline bool readNibbles(const uint8_t* d, int n, int per, bool lowFirst, std::vector<Tone>& out)
{
    std::vector<Tone> got;
    for (int i = 0; i < n; ++i)
    {
        uint8_t rec[26] = {};
        const int bytes = per / 2;
        for (int b = 0; b < bytes; ++b)
        {
            const uint8_t x = d[i * per + 2 * b], y = d[i * per + 2 * b + 1];
            if (x > 15 || y > 15) return false;
            rec[b] = lowFirst ? (uint8_t)(x | (y << 4)) : (uint8_t)((x << 4) | y);
        }
        if (per == 52 && !tapeRecordOk(rec)) return false;
        Tone t;
        std::memcpy(t.data(), per == 52 ? rec + 4 : rec, 21);
        if (!toneValid(t)) return false;
        got.push_back(t);
    }
    out.insert(out.end(), got.begin(), got.end());
    return true;
}

// One SysEx message's data (between F0 and F7): every header length, an optional checksum byte, both nibble orders.
inline bool readMessage(const uint8_t* d, int len, std::vector<Tone>& out)
{
    for (int per : { 42, 52 })
        for (int tail = 0; tail <= 1; ++tail)
            for (int h = 0; h <= 12 && h < len; ++h)
            {
                const int r = len - h - tail;
                if (r < per || r % per) continue;
                for (bool lowFirst : { true, false })
                    if (readNibbles(d + h, r / per, per, lowFirst, out)) return true;
            }
    return false;
}

}  // namespace detail

// Any SysEx / raw file -> tones. Returns how many were read.
inline int parseBankBytes(const std::vector<uint8_t>& f, std::vector<Tone>& out)
{
    const size_t before = out.size();
    if (!f.empty() && f[0] == 0xF0)
    {
        size_t i = 0;
        while (i < f.size())
        {
            if (f[i] != 0xF0) { ++i; continue; }
            size_t j = i + 1;
            while (j < f.size() && f[j] != 0xF7) ++j;
            detail::readMessage(f.data() + i + 1, (int)(j - i - 1), out);
            i = j + 1;
        }
    }
    else if (f.size() >= 26 && f.size() % 26 == 0)
    {
        bool ok = true;
        for (size_t i = 0; i < f.size() && ok; i += 26) ok = detail::tapeRecordOk(f.data() + i);
        if (ok)
            for (size_t i = 0; i < f.size(); i += 26) { Tone t; std::memcpy(t.data(), f.data() + i + 4, 21); out.push_back(t); }
    }
    if (out.size() == before && f.size() >= 21 && f.size() % 21 == 0)
    {
        std::vector<Tone> got;
        for (size_t i = 0; i < f.size(); i += 21) { Tone t; std::memcpy(t.data(), f.data() + i, 21); if (!toneValid(t)) { got.clear(); break; } got.push_back(t); }
        out.insert(out.end(), got.begin(), got.end());
    }
    return (int)(out.size() - before);
}

// ---- tape dumps ------------------------------------------------------------------------------------------------------
// Returns the tones in bank / number order (C-1 .. D-16 on a JX-3P), each record's first good copy.
inline int decodeTape(const dsp::WavData& w, std::vector<Tone>& out)
{
    if (w.channels.empty() || w.channels[0].size() < 1000 || w.sampleRate < 8000) return 0;
    const size_t n = w.channels[0].size();
    const double fs = w.sampleRate;
    // mono, DC removed, then rising zero crossings with a little hysteresis
    std::vector<uint8_t> bits;
    bits.reserve(n / 8);
    double dc = 0.0, lastCross = -1.0;
    float prev = 0.0f;
    bool armed = false;
    double peak = 1e-4;
    for (size_t i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (const auto& c : w.channels) x += c[i];
        x /= (float)w.channels.size();
        dc += (x - dc) * (200.0 / fs);
        const float y = (float)(x - dc);
        peak = std::max(peak * 0.99995, (double)std::fabs(y));
        const float hyst = (float)(peak * 0.08);
        if (y < -hyst) armed = true;
        if (armed && prev <= 0.0f && y > 0.0f)
        {
            const double t = (double)i - 1.0 + (double)(-prev / (y - prev));    // the crossing, between samples
            if (lastCross >= 0.0)
            {
                const double period = t - lastCross;
                const double hz = fs / std::max(1.0, period);
                if (hz > 400.0 && hz < 6500.0) bits.push_back(hz < 1800.0 ? 1 : 0);   // 882 Hz = 1, 3675 Hz = 0
                else bits.push_back(2);                                             // not tape: breaks a frame
            }
            lastCross = t;
            armed = false;
        }
        prev = y;
    }
    // UART frames: 0, eight data bits LSB first, 1 1
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i + 11 <= bits.size();)
    {
        if (bits[i] != 0) { ++i; continue; }
        bool ok = bits[i + 9] == 1 && bits[i + 10] == 1;
        uint8_t b = 0;
        for (int k = 0; k < 8 && ok; ++k)
        {
            if (bits[i + 1 + k] > 1) ok = false;
            else b |= (uint8_t)(bits[i + 1 + k] << k);
        }
        if (!ok) { ++i; continue; }
        bytes.push_back(b);
        i += 11;
    }
    // 26-byte records: slide until a checksum holds
    std::map<int, Tone> byPlace;
    for (size_t i = 0; i + 26 <= bytes.size();)
    {
        if (!detail::tapeRecordOk(&bytes[i])) { ++i; continue; }
        const int place = (bytes[i + 2] & 3) * 16 + (bytes[i + 3] & 15);
        Tone t;
        std::memcpy(t.data(), &bytes[i + 4], 21);
        if (toneValid(t) && byPlace.find(place) == byPlace.end()) byPlace[place] = t;
        i += 26;
    }
    for (const auto& kv : byPlace) out.push_back(kv.second);
    return (int)byPlace.size();
}

// ---- the Patches folder ----------------------------------------------------------------------------------------------
inline std::vector<std::string> listFolder(const std::string& dir)
{
    std::vector<std::string> names;
#if defined(_WIN32)
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "/*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) names.emplace_back(fd.cFileName); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#else
    if (DIR* d = opendir(dir.c_str()))
    {
        while (dirent* e = readdir(d))
            if (e->d_name[0] != '.') names.emplace_back(e->d_name);
        closedir(d);
    }
#endif
    std::sort(names.begin(), names.end());
    return names;
}

inline std::string lowerExt(const std::string& name)
{
    const size_t dot = name.find_last_of('.');
    std::string e = dot == std::string::npos ? "" : name.substr(dot + 1);
    for (auto& c : e) c = (char)std::tolower((unsigned char)c);
    return e;
}

// Bank-and-number label in the instrument's own style: a 32-patch JX-3P bank is C-1..D-16, a 64-patch MKS-30 bank
// A-1..D-16, anything else is numbered.
inline std::string placeLabel(int i, int count)
{
    char buf[16];
    if (count == 32 || count == 64)
    {
        const int bank = (count == 32 ? 2 : 0) + i / 16;
        std::snprintf(buf, sizeof buf, "%c-%d", "ABCD"[bank & 3], i % 16 + 1);
    }
    else std::snprintf(buf, sizeof buf, "%03d", i + 1);
    return buf;
}

// Bytes in a file, or -1. Used to skip files too big to be a patch dump before reading them whole.
inline long fileBytes(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return -1;
    long n = -1;
    if (std::fseek(f, 0, SEEK_END) == 0) n = std::ftell(f);
    std::fclose(f);
    return n;
}

constexpr long kMaxTapeBytes = 24L << 20;   // a tape dump is well under a minute: 24 MB is over two minutes of 48 kHz stereo 24-bit

// Reads every .syx / .bin / .wav in dir (sorted by name) into patches, up to maxCount. Returns the number of files used.
inline int loadPatchFolder(const std::string& dir, std::vector<ImportedPatch>& patches, int maxCount)
{
    int files = 0;
    for (const auto& name : listFolder(dir))
    {
        if ((int)patches.size() >= maxCount) break;
        const std::string ext = lowerExt(name);
        if (ext != "syx" && ext != "bin" && ext != "wav") continue;
        const std::string path = dir + "/" + name;
        std::vector<Tone> tones;
        if (ext == "wav")
        {
            dsp::WavData w;
            const long n = fileBytes(path);
            if (n > 0 && n <= kMaxTapeBytes && dsp::loadWav(path, w)) decodeTape(w, tones);
        }
        else
        {
            std::vector<uint8_t> bytes;
            if (mpc::readFile(path, bytes) && bytes.size() <= (1u << 20)) parseBankBytes(bytes, tones);
        }
        if (tones.empty()) continue;
        ++files;
        std::string stem = name.substr(0, name.find_last_of('.'));
        if (stem.size() > 18) stem = stem.substr(0, 18);
        for (size_t i = 0; i < tones.size() && (int)patches.size() < maxCount; ++i)
        {
            ImportedPatch p;
            p.name = placeLabel((int)i, (int)tones.size()) + " " + stem;
            p.source = name;
            toneToValues(tones[i], p.v.data());
            patches.push_back(std::move(p));
        }
    }
    return files;
}

}  // namespace jcz

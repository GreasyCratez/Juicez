// juicez_presets.h - the built-in programs. Original patches written for Juicez (no factory data from the original
// instrument): each one starts from Init (the parameter defaults) and changes what it needs.
//
// SPDX-License-Identifier: MIT
#pragma once

#include "juicez_params.h"

#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace jcz {

struct PresetSet { const char* id; float v; };
struct Preset { const char* name; std::vector<PresetSet> sets; };

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
        { "Init", {} },
        { "Fresh Squeezed Strings", { { "d1_wave", 0 }, { "d2_wave", 0 }, { "d2_fine", 76 }, { "cutoff", 74 }, { "reso", 10 },
                                      { "vcf_env", 18 }, { "attack", 70 }, { "decay", 80 }, { "sustain", 112 }, { "release", 76 },
                                      { "lfo_rate", 58 }, { "lfo_delay", 70 }, { "dco_lfo", 14 }, { "vca_level", 92 } } },
        { "Pulp Brass", { { "d1_wave", 0 }, { "d2_wave", 0 }, { "d2_fine", 74 }, { "cutoff", 52 }, { "reso", 18 }, { "vcf_env", 62 },
                          { "attack", 34 }, { "decay", 70 }, { "sustain", 92 }, { "release", 44 }, { "keyfollow", 80 },
                          { "vca_level", 96 } } },
        { "Fifth Wheel", { { "d2_tune", 7 }, { "d2_fine", 66 }, { "cutoff", 64 }, { "reso", 30 }, { "vcf_env", 48 },
                           { "attack", 4 }, { "decay", 72 }, { "sustain", 70 }, { "release", 50 }, { "vca_level", 90 } } },
        { "Sync Squeal", { { "xmod", 1 }, { "d2_range", 2 }, { "d2_tune", 3 }, { "dco_env", 70 }, { "dco_modto", 1 }, { "mix", 112 },
                           { "cutoff", 96 }, { "reso", 8 }, { "vcf_env", 20 }, { "attack", 0 }, { "decay", 84 }, { "sustain", 60 },
                           { "release", 34 }, { "vca_level", 86 } } },
        { "Sync Haze", { { "xmod", 1 }, { "d2_range", 1 }, { "d2_tune", 12 }, { "dco_env", 78 }, { "dco_modto", 1 }, { "mix", 96 },
                         { "cutoff", 80 }, { "vcf_env", 30 }, { "attack", 80 }, { "decay", 96 }, { "sustain", 40 }, { "release", 80 },
                         { "dco_lfo", 10 }, { "lfo_rate", 40 }, { "vca_level", 82 } } },
        { "Metal Chimes", { { "xmod", 2 }, { "d1_wave", 2 }, { "d2_wave", 2 }, { "d2_range", 2 }, { "d2_tune", 5 }, { "mix", 100 },
                            { "cutoff", 100 }, { "reso", 8 }, { "vcf_env", 10 }, { "attack", 0 }, { "decay", 92 }, { "sustain", 0 },
                            { "release", 88 }, { "hpf", 1 }, { "vca_level", 86 } } },
        { "Tine Keys", { { "d1_wave", 1 }, { "d2_wave", 2 }, { "d2_range", 2 }, { "mix", 40 }, { "cutoff", 56 }, { "reso", 4 },
                         { "vcf_env", 44 }, { "attack", 0 }, { "decay", 86 }, { "sustain", 24 }, { "release", 56 },
                         { "keyfollow", 96 }, { "velocity", 64 }, { "vca_level", 92 } } },
        { "Rubber Bass", { { "d1_range", 0 }, { "d2_range", 0 }, { "d1_wave", 0 }, { "d2_wave", 2 }, { "d2_fine", 66 }, { "cutoff", 30 },
                           { "reso", 54 }, { "vcf_env", 70 }, { "attack", 0 }, { "decay", 60 }, { "sustain", 30 }, { "release", 20 },
                           { "voicemode", 2 }, { "glide", 30 }, { "chorus", 0 }, { "keyfollow", 70 }, { "vca_level", 124 },
                           { "volume", 127 } } },
        { "Greasy Clav", { { "d1_wave", 1 }, { "d2_wave", 1 }, { "d2_range", 2 }, { "hpf", 2 }, { "cutoff", 50 }, { "reso", 62 },
                         { "vcf_env", 64 }, { "attack", 0 }, { "decay", 52 }, { "sustain", 0 }, { "release", 26 },
                         { "chorus", 0 }, { "velocity", 50 }, { "vca_level", 104 } } },
        { "Hollow Reed", { { "d1_wave", 2 }, { "d2_wave", 2 }, { "d2_range", 2 }, { "mix", 30 }, { "cutoff", 62 }, { "reso", 26 },
                           { "vcf_env", 20 }, { "attack", 22 }, { "decay", 64 }, { "sustain", 100 }, { "release", 36 },
                           { "dco_lfo", 16 }, { "lfo_delay", 64 }, { "lfo_rate", 74 }, { "chorus", 0 }, { "vca_level", 96 } } },
        { "Afterburner", { { "d2_wave", 3 }, { "mix", 108 }, { "cutoff", 56 }, { "reso", 104 }, { "vcf_env", 0 }, { "vcf_lfo", 92 },
                         { "lfo_wave", 0 }, { "lfo_rate", 30 }, { "attack", 60 }, { "decay", 90 }, { "sustain", 110 }, { "release", 90 },
                         { "keyfollow", 30 }, { "vca_level", 112 }, { "volume", 116 } } },
        { "Juice Organ", { { "d1_wave", 2 }, { "d2_wave", 2 }, { "d1_range", 0 }, { "d2_range", 2 }, { "mix", 64 }, { "cutoff", 78 },
                           { "reso", 0 }, { "vcf_env", 0 }, { "vca_mode", 1 }, { "attack", 0 }, { "sustain", 127 }, { "release", 10 },
                           { "dco_lfo", 6 }, { "lfo_rate", 80 }, { "vca_level", 82 } } },
        { "Orbit Pulses", { { "d1_wave", 1 }, { "d2_wave", 0 }, { "d2_range", 2 }, { "d2_fine", 72 }, { "cutoff", 58 }, { "reso", 64 },
                            { "vcf_env", 54 }, { "attack", 0 }, { "decay", 46 }, { "sustain", 0 }, { "release", 30 },
                            { "arp", 3 }, { "arp_rate", 3 }, { "arp_oct", 2 }, { "arp_gate", 70 }, { "vca_level", 120 },
                            { "volume", 112 } } },
        { "Night Shift Pad", { { "d1_wave", 0 }, { "d2_wave", 1 }, { "d2_fine", 80 }, { "cutoff", 84 }, { "reso", 40 }, { "vcf_env", 42 },
                               { "vcf_envpol", 1 }, { "attack", 90 }, { "decay", 100 }, { "sustain", 80 }, { "release", 92 },
                               { "vcf_lfo", 20 }, { "lfo_rate", 36 }, { "vca_level", 108 } } },
        { "Six Stack Lead", { { "voicemode", 1 }, { "unidetune", 40 }, { "d1_wave", 0 }, { "d2_wave", 1 }, { "cutoff", 70 },
                              { "reso", 34 }, { "vcf_env", 40 }, { "attack", 2 }, { "decay", 70 }, { "sustain", 96 }, { "release", 34 },
                              { "glide", 34 }, { "lfo_delay", 80 }, { "dco_lfo", 18 }, { "vca_level", 70 } } },
        { "Plucked Arp", { { "d1_wave", 0 }, { "d2_wave", 2 }, { "d2_range", 2 }, { "cutoff", 48 }, { "reso", 48 }, { "vcf_env", 70 },
                           { "attack", 0 }, { "decay", 40 }, { "sustain", 0 }, { "release", 30 }, { "arp", 1 }, { "arp_rate", 3 },
                           { "arp_oct", 3 }, { "arp_gate", 50 }, { "hold", 1 }, { "vca_level", 124 }, { "volume", 116 } } },
        { "Harpsy", { { "d1_wave", 1 }, { "d2_wave", 0 }, { "d2_range", 2 }, { "hpf", 1 }, { "cutoff", 70 }, { "reso", 20 },
                      { "vcf_env", 40 }, { "attack", 0 }, { "decay", 70 }, { "sustain", 0 }, { "release", 60 }, { "vca_level", 100 } } },
        { "Sub Pressure", { { "d1_range", 0 }, { "d2_range", 0 }, { "d1_wave", 2 }, { "d2_wave", 0 }, { "d2_tune", -12 }, { "mix", 30 },
                            { "cutoff", 34 }, { "reso", 20 }, { "vcf_env", 30 }, { "attack", 0 }, { "decay", 70 }, { "sustain", 90 },
                            { "release", 24 }, { "voicemode", 2 }, { "chorus", 0 }, { "vca_level", 120 }, { "volume", 124 } } },
        { "Bell Tower", { { "xmod", 2 }, { "d1_wave", 2 }, { "d2_wave", 0 }, { "d2_tune", 7 }, { "d2_range", 2 }, { "mix", 90 },
                          { "cutoff", 92 }, { "vcf_env", 20 }, { "attack", 0 }, { "decay", 104 }, { "sustain", 0 }, { "release", 104 },
                          { "vca_level", 100 } } },
        { "Wah Comp", { { "d1_wave", 0 }, { "d2_wave", 1 }, { "cutoff", 36 }, { "reso", 84 }, { "vcf_env", 74 }, { "attack", 20 },
                        { "decay", 56 }, { "sustain", 20 }, { "release", 34 }, { "velocity", 40 }, { "vca_level", 112 } } },
        { "Chorus Glass", { { "d1_wave", 2 }, { "d2_wave", 1 }, { "d1_range", 2 }, { "d2_range", 2 }, { "d2_fine", 78 }, { "cutoff", 90 },
                            { "reso", 12 }, { "vcf_env", 16 }, { "attack", 30 }, { "decay", 90 }, { "sustain", 60 }, { "release", 84 },
                            { "vca_level", 90 } } },
    };
    return list;
}

// Plain values for preset i, in parameter order (defaults for everything it does not set).
inline std::vector<float> presetValues(const Preset& p)
{
    std::vector<float> v(kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[i] = (float)kDefs[i].def;
    for (const auto& s : p.sets)
        for (int i = 0; i < kNumParams; ++i)
            if (std::strcmp(kDefs[i].id, s.id) == 0) { v[i] = s.v; break; }
    return v;
}

// Every id used by a preset exists (checked by the tests).
inline bool presetIdsValid(std::string& bad)
{
    for (const auto& p : presets())
        for (const auto& s : p.sets)
        {
            bool ok = false;
            for (int i = 0; i < kNumParams; ++i) ok |= std::strcmp(kDefs[i].id, s.id) == 0;
            if (!ok) { bad = std::string(p.name) + ": " + s.id; return false; }
        }
    return true;
}

}  // namespace jcz

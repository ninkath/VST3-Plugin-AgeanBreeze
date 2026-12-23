#pragma once

#include <array>
#include "DSP/Engine.h"

/*  The eight factory patches. Speeds are the knob settings; the 3x footswitch multiplies the
    WaterFall speed on top. Global settings (input, mix, spread, order, sync) stay at their defaults. */
struct FactoryPreset
{
    const char* name;
    BreezeEngine::Settings s;
};

inline const std::array<FactoryPreset, 8>& getFactoryPresets()
{
    static const std::array<FactoryPreset, 8> presets = []
    {
        std::array<FactoryPreset, 8> a {};
        auto make = [] (const char* name, bool phOn, float phHz, bool cvOn, bool vib, bool deep, float cvHz, float depth, bool x3)
        {
            FactoryPreset p;
            p.name = name;
            p.s.phaserOn = phOn;  p.s.phaserHz = phHz;
            p.s.cvOn = cvOn;      p.s.vibrato = vib;  p.s.deep = deep;  p.s.cvHz = cvHz;  p.s.cvDepth = depth;
            p.s.multiplier = x3;
            p.s.inputDb = 0.0f;   p.s.mix = 1.0f;  p.s.spread = 0.6f;  p.s.chorusFirst = false;
            return p;
        };
        //            name                        phaser        chorus/vibrato                       3x
        a[0] = make ("Agean Default",           false, 0.60f, true,  false, false, 1.20f, 0.45f, false);   // lush 80s chorus
        a[1] = make ("Sunset Phase",            true,  0.60f, false, false, false, 1.20f, 0.45f, false);   // warm 2-stage sweep
        a[2] = make ("Athens Rotary",           false, 0.60f, true,  true,  true,  2.10f, 0.65f, true);    // 6.3 Hz rotor
        a[3] = make ("Hendrix Tide",            true,  1.80f, true,  true,  true,  1.90f, 0.70f, false);   // deep uni-vibe
        a[4] = make ("Warped Vinyl",            false, 0.60f, true,  true,  true,  0.80f, 0.55f, false);   // tape wobble
        a[5] = make ("Mediterranean Shimmer",   true,  0.35f, true,  false, true,  0.90f, 0.80f, false);   // stacked jet
        a[5].s.inputDb = 3.0f;   // two modulations stacked lose a little level; this matches the others
        a[6] = make ("Ring-Mod Waterfall",      true,  4.50f, true,  true,  true,  8.50f, 0.90f, true);    // 25.5 Hz warble
        a[7] = make ("Subtle Doubler",          false, 0.60f, true,  false, false, 0.25f, 0.25f, false);   // width, no wobble
        return a;
    }();
    return presets;
}

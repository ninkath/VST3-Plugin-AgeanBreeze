#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <array>

/*  Agean Breeze signal chain, stereo:
        input gain -> [Ripple phaser -> WaterFall chorus/vibrato]  (order can be swapped) -> dry/wet mix
    Ripple:    two first-order all-pass stages swept by an LFO through a lamp/photocell response
               (quick to brighten, slow to fade), mixed with the dry signal for one soft notch.
    WaterFall: bucket-brigade delay per channel with anti-alias and reconstruction low-passes
               around 7 kHz and gentle saturation. Chorus = 50/50, Vibrato = 100 % wet.
    3x:        multiplies the WaterFall speed, spinning up in about 150 ms like a rotor. */
class BreezeEngine
{
public:
    struct Settings
    {
        bool  phaserOn = false;
        float phaserHz = 0.6f;
        bool  cvOn = true;
        float cvHz = 1.2f;            // before the 3x multiplier
        float cvDepth = 0.45f;        // 0..1
        bool  vibrato = false;        // false = chorus (50/50), true = vibrato (100 % wet)
        bool  deep = false;           // intensity: false = "-" (classic), true = "+" (deep)
        bool  multiplier = false;     // 3x
        bool  chorusFirst = false;    // order swap
        float inputDb = 0.0f;
        float mix = 1.0f;             // 0 = dry .. 1 = fully processed
        float spread = 0.6f;          // stereo LFO offset, 0..1

        // Tempo sync: when > 0 the LFO is locked to the song position, one cycle per this many beats
        double phaserBeats = 0.0, cvBeats = 0.0;
    };

    struct Transport { bool playing = false; double ppq = 0.0; double bpm = 120.0; };

    static constexpr float swingMinusMs = 2.5f, swingPlusMs = 6.0f;   // delay swing at full depth, slow speeds

    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setSettings (const Settings& s) { settings = s; }
    void process (juce::AudioBuffer<float>&, const Transport&);

    // For the GUI LEDs (0..1)
    float getPhaserLfo() const noexcept { return phaserLfoUi.load(); }
    float getChorusLfo() const noexcept { return cvLfoUi.load(); }
    float getMultiplier() const noexcept { return multUi.load(); }

private:
    struct Ramp
    {
        float value = 0.0f, step = 0.0f;
        void setTime (float samples) { step = 1.0f / juce::jmax (1.0f, samples); }
        float next (float target) noexcept
        {
            if (value < target) value = juce::jmin (target, value + step);
            else if (value > target) value = juce::jmax (target, value - step);
            return value;
        }
    };

    struct OnePole
    {
        float s = 0.0f;
        float process (float x, float coef) noexcept { s = x + (s - x) * coef; return s; }
    };

    struct Svf   // TPT state-variable low-pass, 2 poles
    {
        float g = 0.0f, k = 1.414f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
        void set (float fc, float q, float fs);
        void reset() { ic1 = ic2 = 0.0f; }
        float process (float x) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            return v2;
        }
    };

    struct PhaserChannel
    {
        float s1 = 0.0f, s2 = 0.0f, lamp = 0.0f, fb = 0.0f;
        void reset() { s1 = s2 = lamp = fb = 0.0f; }
    };

    struct BbdChannel
    {
        std::vector<float> line;
        int write = 0;
        Svf pre, post;
        void reset() { std::fill (line.begin(), line.end(), 0.0f); write = 0; pre.reset(); post.reset(); }
    };

    float phaserSample (PhaserChannel&, float x, float lfo01) noexcept;
    float bbdSample (BbdChannel&, float x, float delaySamples) noexcept;
    static double lockedPhase (double ppq, double beats) { const double c = ppq / beats; return c - std::floor (c); }

    Settings settings;
    double fs = 48000.0;
    int mask = 0;

    std::array<PhaserChannel, 2> ph;
    std::array<BbdChannel, 2> bbd;
    double phaserPhase = 0.0, cvPhase = 0.0;

    // Smoothed state
    float sPhaserInc = 0.0f, sCvInc = 0.0f, mult = 1.0f, sDepth = 0.0f, sCentreMs = 0.0f, sBaseMs = 0.0f, sWet = 0.5f,
          sInput = 1.0f, sMix = 1.0f, sSpread = 0.6f;
    float smoothCoef = 0.0f, rateCoef = 0.0f, multUpCoef = 0.0f, multDownCoef = 0.0f, centreCoef = 0.0f;
    float lampRise = 0.0f, lampFall = 0.0f;
    Ramp phaserMix, cvMix, orderFade;
    bool currentChorusFirst = false;
    int orderHold = 0;
    bool firstBlock = true;

    std::atomic<float> phaserLfoUi { 0.0f }, cvLfoUi { 0.0f }, multUi { 1.0f };
};

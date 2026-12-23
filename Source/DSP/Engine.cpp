#include "Engine.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float twoPi = MathConstants<float>::twoPi;
    constexpr float pi = MathConstants<float>::pi;

    inline float softSat (float x) noexcept
    {
        // Gentle BBD/compander-style saturation, unity gain for small signals
        const float a = std::abs (x);
        return a < 0.5f ? x : std::copysign (0.5f + (a - 0.5f) / (1.0f + 1.6f * (a - 0.5f)), x);
    }

    // Rounded triangle (classic BBD chorus sweep), -1..1
    inline float roundedTriangle (double phase) noexcept
    {
        const float t = 4.0f * (float) std::abs (phase - 0.5) - 1.0f;   // triangle
        return t * (1.5f - 0.5f * t * t);                                // soften the corners
    }
}

void BreezeEngine::Svf::set (float fc, float q, float sampleRate)
{
    g = std::tan (pi * jmin (fc, 0.45f * sampleRate) / sampleRate);
    k = 1.0f / q;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void BreezeEngine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    const float f = (float) fs;

    int size = 1;
    while (size < (int) (0.03 * fs) + 8) size <<= 1;
    mask = size - 1;
    for (auto& c : bbd)
    {
        c.line.assign ((size_t) size, 0.0f);
        // Two 2-pole low-passes around the delay, like the anti-alias and reconstruction filters
        c.pre.set (7500.0f, 0.707f, f);
        c.post.set (6800.0f, 0.6f, f);
    }

    smoothCoef   = std::exp (-1.0f / (0.02f * f));
    rateCoef     = std::exp (-1.0f / (0.05f * f));
    multUpCoef   = std::exp (-1.0f / (0.05f * f));    // ~95 % of the way in 150 ms
    multDownCoef = std::exp (-1.0f / (0.10f * f));    // a rotor coasts down a little slower
    centreCoef   = std::exp (-1.0f / (0.06f * f));
    lampRise     = std::exp (-1.0f / (0.004f * f));   // lamp brightens fast...
    lampFall     = std::exp (-1.0f / (0.030f * f));   // ...and the photocell lets go slowly

    phaserMix.setTime (0.02f * f);
    cvMix.setTime (0.02f * f);
    orderFade.setTime (0.008f * f);
    reset();
}

void BreezeEngine::reset()
{
    for (auto& c : ph) c.reset();
    for (auto& c : bbd) c.reset();
    firstBlock = true;
}

float BreezeEngine::phaserSample (PhaserChannel& c, float x, float lfo01) noexcept
{
    // Lamp + LDR: asymmetric response gives the lopsided "throb" of optical phasers
    const float target = lfo01 * lfo01 * (3.0f - 2.0f * lfo01);
    c.lamp = target + (c.lamp - target) * (target > c.lamp ? lampRise : lampFall);

    // Notch sweeps about 180 Hz .. 2 kHz
    const float fc = 180.0f * std::exp (2.4f * c.lamp);
    const float g = std::tan (pi * fc / (float) fs);
    const float G = g / (1.0f + g);

    const float in = x + 0.2f * c.fb;   // a touch of feedback for a vocal edge
    float v = (in - c.s1) * G;  const float lp1 = v + c.s1;  c.s1 = lp1 + v;
    const float ap1 = 2.0f * lp1 - in;
    v = (ap1 - c.s2) * G;       const float lp2 = v + c.s2;  c.s2 = lp2 + v;
    const float ap2 = 2.0f * lp2 - ap1;
    c.fb = ap2;

    // 0.8 cancels the feedback gain; 1.2 makes up for the energy the notch takes out of a guitar
    return 1.3f * 0.5f * (x + 0.8f * ap2);
}

float BreezeEngine::bbdSample (BbdChannel& c, float x, float d) noexcept
{
    c.line[(size_t) c.write] = softSat (c.pre.process (x));

    // 4-point Hermite read
    const float pos = (float) c.write - d;
    const int i = (int) std::floor (pos);
    const float t = pos - (float) i;
    const float xm1 = c.line[(size_t) ((i - 1) & mask)], x0 = c.line[(size_t) (i & mask)];
    const float x1 = c.line[(size_t) ((i + 1) & mask)], x2 = c.line[(size_t) ((i + 2) & mask)];
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    const float y = ((c3 * t + c2) * t + c1) * t + x0;

    c.write = (c.write + 1) & mask;
    return c.post.process (y);
}

void BreezeEngine::process (AudioBuffer<float>& buffer, const Transport& tp)
{
    const int n = buffer.getNumSamples();
    const int numCh = jmin (2, buffer.getNumChannels());
    if (n == 0 || numCh == 0) return;
    const auto& s = settings;
    const float f = (float) fs;

    // ---- Tempo lock: jump the LFOs to the song position while the transport runs
    if (tp.playing)
    {
        if (s.phaserBeats > 0.0) phaserPhase = lockedPhase (tp.ppq, s.phaserBeats);
        if (s.cvBeats > 0.0 && ! s.multiplier && std::abs (mult - 1.0f) < 0.001f) cvPhase = lockedPhase (tp.ppq, s.cvBeats);
    }

    const float tPhaserInc = s.phaserHz / f;
    const float tCvInc = s.cvHz / f;
    const float tMult = s.multiplier ? 3.0f : 1.0f;
    const float swingMs = (s.deep ? swingPlusMs : swingMinusMs);
    const float tBase = s.vibrato ? 0.8f : 6.0f;   // vibrato sits as close to zero delay as the swing allows
    const float tWet = s.vibrato ? 1.0f : 0.5f;
    const float tInput = Decibels::decibelsToGain (s.inputDb);

    if (firstBlock)
    {
        sPhaserInc = tPhaserInc;  sCvInc = tCvInc;  mult = tMult;  sDepth = s.cvDepth * swingMs;
        sBaseMs = tBase;  sWet = tWet;  sInput = tInput;  sMix = s.mix;  sSpread = s.spread;
        phaserMix.value = s.phaserOn ? 1.0f : 0.0f;
        cvMix.value = s.cvOn ? 1.0f : 0.0f;
        orderFade.value = 1.0f;
        currentChorusFirst = s.chorusFirst;
        firstBlock = false;
    }

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        // ---- Smoothing
        sPhaserInc = tPhaserInc + (sPhaserInc - tPhaserInc) * rateCoef;
        sCvInc     = tCvInc + (sCvInc - tCvInc) * rateCoef;
        mult       = tMult + (mult - tMult) * (tMult > mult ? multUpCoef : multDownCoef);
        sDepth     = s.cvDepth * swingMs + (sDepth - s.cvDepth * swingMs) * smoothCoef;
        sBaseMs    = tBase + (sBaseMs - tBase) * centreCoef;
        sWet       = tWet + (sWet - tWet) * smoothCoef;
        sInput     = tInput + (sInput - tInput) * smoothCoef;
        sMix       = s.mix + (sMix - s.mix) * smoothCoef;
        sSpread    = s.spread + (sSpread - s.spread) * smoothCoef;

        // ---- LFOs
        phaserPhase += sPhaserInc;  if (phaserPhase >= 1.0) phaserPhase -= 1.0;
        const float cvRateHz = sCvInc * mult * f;
        cvPhase += sCvInc * mult;   if (cvPhase >= 1.0) cvPhase -= 1.0;

        auto phaserLfo = [this] (double off) { return 0.5f + 0.5f * std::sin (twoPi * (float) (phaserPhase + off)); };
        auto cvLfo = [this, &s] (double off)
        {
            double p = cvPhase + off; p -= std::floor (p);
            return s.vibrato ? std::sin (twoPi * (float) p) : roundedTriangle (p);
        };
        const float pl = phaserLfo (0.0), pr = phaserLfo (0.25 * sSpread);
        const float cl = cvLfo (0.0), cr = cvLfo (0.5 * sSpread);

        // Keep the delay from ever running backwards (pitch would fold) at extreme speeds
        const float maxSwingMs = 0.85f / (twoPi * jmax (0.01f, cvRateHz)) * 1000.0f;
        // The swing narrows above ~2 Hz, so fast settings warble instead of detuning wildly
        // (pitch swing grows with speed at slow rates and levels off at fast rates)
        const float rateTaper = 1.0f / std::sqrt (1.0f + (cvRateHz * 0.5f) * (cvRateHz * 0.5f));
        const float swing = jmin (sDepth * rateTaper, maxSwingMs);
        const float tCentre = sBaseMs + swing;
        sCentreMs = tCentre + (sCentreMs - tCentre) * centreCoef;
        const float dL = (sCentreMs + swing * cl) * 0.001f * f;
        const float dR = (sCentreMs + swing * cr) * 0.001f * f;

        const float pMix = phaserMix.next (s.phaserOn ? 1.0f : 0.0f);
        const float cMix = cvMix.next (s.cvOn ? 1.0f : 0.0f);

        // Order swap: fade out, switch, fade back in (8 ms each way)
        // (after switching, wait 12 ms at silence-of-effect so the delay line and filters refill cleanly)
        if (orderHold > 0) --orderHold;
        const float fade = orderFade.next (s.chorusFirst == currentChorusFirst && orderHold == 0 ? 1.0f : 0.0f);
        if (fade <= 0.0f && s.chorusFirst != currentChorusFirst) { currentChorusFirst = s.chorusFirst; orderHold = (int) (0.012f * f); }

        const float inL = L[i] * sInput;
        const float inR = (R != nullptr ? R[i] : L[i]) * sInput;

        auto phaser = [&] (float x, int ch, float lfo)
        {
            const float y = phaserSample (ph[(size_t) ch], x, lfo);   // always running, so switching on is seamless
            return x + pMix * (y - x);
        };
        auto chorus = [&] (float x, int ch, float d)
        {
            const float w = bbdSample (bbd[(size_t) ch], x, d);
            // Chorus: equal dry and wet, slightly above 0.5 each to make up for the comb-filter dip
            const float comp = 1.0f + 0.4f * (1.0f - sWet);    // 1.2 in chorus mode, 1.0 in vibrato mode
            const float y = comp * ((1.0f - sWet) * x + sWet * w);
            return x + cMix * (y - x);
        };

        float yL, yR;
        if (! currentChorusFirst)
        {
            yL = chorus (phaser (inL, 0, pl), 0, dL);
            yR = chorus (phaser (inR, 1, pr), 1, dR);
        }
        else
        {
            yL = phaser (chorus (inL, 0, dL), 0, pl);
            yR = phaser (chorus (inR, 1, dR), 1, pr);
        }

        yL = inL + fade * (yL - inL);
        yR = inR + fade * (yR - inR);

        const float outL = inL + sMix * (yL - inL);
        const float outR = inR + sMix * (yR - inR);

        if (R != nullptr) { L[i] = outL; R[i] = outR; }
        else              L[i] = 0.5f * (outL + outR);

        if (i == n - 1)
        {
            phaserLfoUi.store (pl);
            cvLfoUi.store (0.5f + 0.5f * cl);
            multUi.store (mult);
        }
    }
}

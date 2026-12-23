// Offline measurements of the Agean Breeze engine.
#include <juce_dsp/juce_dsp.h>
#include "DSP/Engine.h"
#include "Presets.h"

#include <cstdio>
#include <chrono>

using namespace juce;

static const double fs = 48000.0;

struct Stereo { std::vector<float> L, R; };

static Stereo run (BreezeEngine& e, const std::vector<float>& in, BreezeEngine::Transport tp = {}, int block = 256,
                   std::function<void (int)> perBlock = {})
{
    Stereo o; o.L.resize (in.size()); o.R.resize (in.size());
    AudioBuffer<float> buf (2, block);
    for (size_t pos = 0; pos < in.size(); pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, in.size() - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
        if (perBlock) perBlock ((int) pos);
        e.process (buf, tp);
        if (tp.playing) tp.ppq += n / fs * tp.bpm / 60.0;
        for (int i = 0; i < n; ++i) { o.L[pos + (size_t) i] = buf.getSample (0, i); o.R[pos + (size_t) i] = buf.getSample (1, i); }
    }
    return o;
}

static std::vector<float> sine (double f, double sec, float amp = 0.3f)
{
    std::vector<float> v ((size_t) (sec * fs));
    for (size_t i = 0; i < v.size(); ++i) v[i] = amp * (float) std::sin (MathConstants<double>::twoPi * f * (double) i / fs);
    return v;
}

static std::vector<float> plucks (double sec)
{
    std::vector<float> v ((size_t) (sec * fs), 0.0f);
    const double notes[] = { 82.4, 110.0, 146.8, 196.0, 246.9, 329.6 };
    Random r (3);
    for (int k = 0; k * 0.25 < sec; ++k)
    {
        const double f0 = notes[k % 6] * (k % 3 == 0 ? 2.0 : 1.0);
        for (size_t i = (size_t) (k * 0.25 * fs); i < v.size(); ++i)
        {
            const double t = (double) i / fs - k * 0.25;
            if (t > 1.5) break;
            double s = 0; for (int h = 1; h <= 8; ++h) s += std::sin (MathConstants<double>::twoPi * f0 * h * t) / h * std::exp (-t * (2.0 + h));
            v[i] += (float) (0.25 * s);
        }
    }
    return v;
}

static double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10.0 * std::log10 (s / (double) (b - a) + 1e-30);
}

/** Instantaneous frequency of a near-sinusoid from zero crossings (Hz per half period). */
static std::vector<std::pair<double, double>> zeroCrossFreq (const std::vector<float>& x, size_t a, size_t b)
{
    std::vector<std::pair<double, double>> out;
    double last = -1;
    for (size_t i = a + 1; i < b; ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (double) (x[i - 1] - x[i]);
            if (last >= 0) out.push_back ({ t / fs, fs / (t - last) });
            last = t;
        }
    return out;
}

static BreezeEngine::Settings off()
{
    BreezeEngine::Settings s; s.phaserOn = false; s.cvOn = false; s.multiplier = false; return s;
}

int main()
{
    // ---- Everything off: must be a clean wire
    {
        BreezeEngine e; e.prepare (fs, 256); e.setSettings (off());
        auto in = plucks (2.0);
        auto o = run (e, in);
        float diff = 0; for (size_t i = 0; i < in.size(); ++i) diff = std::max (diff, std::abs (o.L[i] - in[i]));
        std::printf ("Both sides off: max difference from input %.2g\n", diff);
    }

    // ---- Ripple phaser: how deep the notch is when it passes a tone, and where it sweeps
    {
        std::printf ("Ripple phaser, a steady tone's level as the notch sweeps past (0.6 Hz):\n");
        for (double f : { 150.0, 300.0, 600.0, 1200.0, 2400.0, 5000.0 })
        {
            BreezeEngine e; e.prepare (fs, 256); auto s = off(); s.phaserOn = true; s.phaserHz = 0.6f; e.setSettings (s);
            auto o = run (e, sine (f, 6.0));
            double lo = 1e9, hi = -1e9;
            const size_t win = (size_t) (fs / f * 4);
            for (size_t a = (size_t) fs; a + win < o.L.size(); a += win / 2) { const double r = rmsDb (o.L, a, a + win); lo = std::min (lo, r); hi = std::max (hi, r); }
            std::printf ("  %5.0f Hz: level swings %5.1f dB (from %.1f to %.1f dB re input)\n", f, hi - lo, lo - rmsDb (sine (f, 1.0), 0, (size_t) fs), hi - rmsDb (sine (f, 1.0), 0, (size_t) fs));
        }
    }

    // ---- WaterFall tone: the BBD low-pass (vibrato, depth 0, so the delay holds still)
    {
        std::printf ("WaterFall BBD tone, depth 0 (response re 1 kHz):");
        double ref = 0;
        for (double f : { 1000.0, 3000.0, 5000.0, 6500.0, 8000.0, 10000.0, 14000.0 })
        {
            BreezeEngine e; e.prepare (fs, 256); auto s = off(); s.cvOn = true; s.vibrato = true; s.cvDepth = 0.0f; e.setSettings (s);
            auto o = run (e, sine (f, 0.5, 0.1f));
            const double r = rmsDb (o.L, (size_t) (0.2 * fs), o.L.size());
            if (f == 1000.0) ref = r;
            std::printf ("  %.0fk %+.1f", f / 1000.0, r - ref);
        }
        std::printf (" dB\n");
    }

    // ---- Pitch swing and rate of each modulation preset, measured on a 1 kHz tone (left channel)
    {
        std::printf ("Factory presets on a 1 kHz tone (pitch swing, modulation rate) and on plucked guitar (level):\n");
        const auto& presets = getFactoryPresets();
        for (size_t k = 0; k < presets.size(); ++k)
        {
            // Pitch is read on the wet signal alone (in chorus mode the dry half would hide it)
            auto wetOnly = presets[k].s; wetOnly.mix = 1.0f;
            if (wetOnly.cvOn && ! wetOnly.vibrato) { wetOnly.vibrato = true; }
            BreezeEngine e; e.prepare (fs, 256); e.setSettings (wetOnly);
            auto o = run (e, sine (1000.0, 6.0));
            auto zc = zeroCrossFreq (o.L, (size_t) (2.0 * fs), o.L.size());
            double fmin = 1e9, fmax = 0;
            for (auto& z : zc) { fmin = std::min (fmin, z.second); fmax = std::max (fmax, z.second); }
            // Modulation rate: count upward crossings of the mean frequency
            double mean = 0; for (auto& z : zc) mean += z.second; mean /= (double) zc.size();
            int ups = 0; bool above = zc[0].second > mean;
            for (auto& z : zc) { const bool a = z.second > mean + 0.3 * (fmax - mean); const bool b = z.second < mean - 0.3 * (mean - fmin);
                                 if (a && ! above) { ++ups; above = true; } else if (b) above = false; }
            const double secs = zc.back().first - zc.front().first;
            const double cents = 1200.0 * std::log2 (fmax / fmin) * 0.5;

            BreezeEngine e2; e2.prepare (fs, 256); e2.setSettings (presets[k].s);
            auto g = plucks (6.0);
            auto o2 = run (e2, g);
            const double lvl = rmsDb (o2.L, (size_t) fs, g.size()) - rmsDb (g, (size_t) fs, g.size());
            const double lr = rmsDb (o2.R, (size_t) fs, g.size()) - rmsDb (o2.L, (size_t) fs, g.size());
            std::printf ("  %02d %-22s pitch +-%5.1f cents at %5.2f Hz | guitar level %+.1f dB, R-L %+.1f dB\n",
                         (int) k + 1, presets[k].name, cents, cents > 1.0 ? ups / secs : 0.0, lvl, lr);
        }
    }

    // ---- 3x spin-up time
    {
        BreezeEngine e; e.prepare (fs, 64); auto s = getFactoryPresets()[2].s; s.multiplier = false; e.setSettings (s);
        std::vector<float> in ((size_t) (1.5 * fs), 0.0f);
        double t95 = -1, tDown = -1;
        run (e, in, {}, 64, [&] (int pos)
        {
            const double t = pos / fs;
            if (pos == (int) (0.5 * fs) / 64 * 64) { s.multiplier = true; e.setSettings (s); }
            if (pos == (int) (1.0 * fs) / 64 * 64) { s.multiplier = false; e.setSettings (s); }
            if (t95 < 0 && e.getMultiplier() >= 2.9f) t95 = t - 0.5;
            if (t > 1.0 && tDown < 0 && e.getMultiplier() <= 1.1f) tDown = t - 1.0;
        });
        std::printf ("3x: reaches 95 %% of full speed in %.0f ms, back to normal in %.0f ms\n", t95 * 1000.0, tDown * 1000.0);
    }

    // ---- Tempo sync: 1/4 notes at 120 BPM must give 2 Hz, locked to the beat
    {
        BreezeEngine e; e.prepare (fs, 256); auto s = off(); s.cvOn = true; s.vibrato = true; s.deep = true; s.cvDepth = 0.6f;
        s.cvHz = 2.0f; s.cvBeats = 1.0; e.setSettings (s);
        BreezeEngine::Transport tp; tp.playing = true; tp.bpm = 120.0; tp.ppq = 0.25;   // start a quarter into the beat
        auto o = run (e, sine (1000.0, 3.0), tp);
        auto zc = zeroCrossFreq (o.L, (size_t) (1.0 * fs), o.L.size());
        // Highest pitch is where the delay shrinks fastest: sine phase 0.5 -> 0.5 beat into each beat
        double best = 0, bestT = 0; for (auto& z : zc) if (z.second > best) { best = z.second; bestT = z.first; }
        const double beatPos = std::fmod ((bestT + 0.25 * 0.5) * 2.0, 1.0);   // ppq at that time, fractional
        std::printf ("Tempo sync 1/4 at 120 BPM: pitch peak at beat fraction %.2f (sine model predicts ~0.50)\n", beatPos);
    }

    // ---- Order swap: no click
    {
        BreezeEngine e; e.prepare (fs, 256); auto s = getFactoryPresets()[3].s; e.setSettings (s);
        auto in = sine (220.0, 1.0, 0.3f);
        float worst = 0, normal = 0;
        auto o = run (e, in, {}, 256, [&] (int pos) { if (pos == 256 * 100) { s.chorusFirst = true; e.setSettings (s); } });
        for (size_t i = 1; i < o.L.size(); ++i)
        {
            const float d = std::abs (o.L[i] - o.L[i - 1]);
            if (i > 25600 && i < 25600 + 2400) worst = std::max (worst, d); else if (i > 9600) normal = std::max (normal, d);
        }
        std::printf ("Order swap while playing: largest sample step %.4f vs %.4f in normal playing\n", worst, normal);
    }

    // ---- Extreme settings stay finite
    {
        BreezeEngine e; e.prepare (fs, 256); auto s = getFactoryPresets()[6].s; s.inputDb = 12.0f; s.cvHz = 10.0f; s.cvDepth = 1.0f; s.phaserHz = 8.0f;
        e.setSettings (s);
        auto o = run (e, plucks (3.0));
        bool ok = true; float pk = 0; for (float v : o.L) { ok &= std::isfinite (v); pk = std::max (pk, std::abs (v)); }
        std::printf ("Everything at maximum (+12 dB in, 30 Hz): %s, peak %.2f\n", ok ? "finite" : "NaN!", pk);
    }

    // ---- CPU
    {
        BreezeEngine e; e.prepare (fs, 512); auto s = getFactoryPresets()[3].s; e.setSettings (s);
        auto in = plucks (10.0);
        const auto t0 = std::chrono::steady_clock::now();
        run (e, in, {}, 512);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 10 s stereo with both sides on in %.0f ms (%.1f%% of one core)\n", ms, ms / 100.0);
    }
    return 0;
}

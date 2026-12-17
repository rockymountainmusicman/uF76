// JUCE-free sanity checks for the uF76 optical compressor model.
#include "OpticalComp.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf ("FAIL: %s\n", msg); ++failures; } } while (0)

static const double fs = 48000.0;

// Feeds a 1 kHz tone (peak amplitude amp) for `seconds`; returns final gain reduction in dB.
static double steadyReduction (uf76::Params p, double amp, double seconds)
{
    uf76::OpticalCompressor c;
    c.setTarget (p);
    c.prepare (fs);
    const int n = (int) (seconds * fs);
    for (int i = 0; i < n; ++i)
    {
        double x[2] = { amp * std::sin (2 * uf76::pi * 1000.0 * i / fs), 0.0 };
        c.processFrame (x, 1);
    }
    return c.getGainReductionDb();
}

static double harmonic (const std::vector<double>& x, double f)
{
    double re = 0, im = 0;
    for (size_t n = 0; n < x.size(); ++n)
    {
        const double w = 2.0 * uf76::pi * f * (double) n / fs;
        re += x[n] * std::cos (w); im -= x[n] * std::sin (w);
    }
    return std::sqrt (re * re + im * im) * 2.0 / (double) x.size();
}

int main()
{
    // 1. Photocell mapping is self-consistent and reaches ~40 dB
    {
        CHECK (std::abs (uf76::cellGain (0.0) - 1.0) < 1e-9, "no light = unity gain");
        const double full = -20.0 * std::log10 (uf76::cellGain (1.0));
        std::printf ("cell max reduction = %.1f dB\n", full);
        CHECK (full > 38.0 && full < 42.0, "full light gives about 40 dB");
        for (double gr : { 1.0, 6.0, 15.0, 30.0 })
        {
            const double back = -20.0 * std::log10 (uf76::cellGain (uf76::lightForReductionDb (gr)));
            CHECK (std::abs (back - gr) < 0.01, "light <-> reduction round trip");
        }
    }

    // 2. Static curve: knee, ratio, monotonic
    {
        CHECK (uf76::staticReductionDb (-40.0, 4.0) == 0.0, "no reduction well below threshold");
        const double g4  = uf76::staticReductionDb (-8.0, 4.0);    // 12 dB over
        const double g20 = uf76::staticReductionDb (-8.0, 20.0);
        CHECK (std::abs (g4 - 9.0) < 1e-9, "4:1 at 12 dB over = 9 dB");
        CHECK (g20 > g4, "20:1 reduces more than 4:1");
    }

    // 3. Steady-state reduction follows the curve and grows with input level and ratio
    {
        uf76::Params p; p.inputDb = 0.0; p.ratioIndex = 0;
        const double gr = steadyReduction (p, 0.316, 8.0);       // -10 dBFS peak, about 7 dB over
        std::printf ("steady GR 4:1 = %.2f dB (curve says 5.25)\n", gr);
        CHECK (gr > 4.5 && gr < 6.0, "steady reduction matches the static curve");

        p.inputDb = 12.0;
        const double grHot = steadyReduction (p, 0.316, 8.0);
        CHECK (grHot > gr + 4.0, "more input -> more reduction");

        p.inputDb = 0.0; p.ratioIndex = 3;
        CHECK (steadyReduction (p, 0.316, 8.0) > gr, "higher ratio -> more reduction");
    }

    // 4. Release has two stages: quick partial recovery, then a slow tail
    {
        uf76::Params p; p.inputDb = 6.0; p.ratioIndex = 1; p.attack = 0.5; p.release = 0.3;
        uf76::OpticalCompressor c; c.setTarget (p); c.prepare (fs);
        const int burst = (int) (1.0 * fs);
        for (int i = 0; i < burst; ++i)
        { double x[2] = { 0.5 * std::sin (2 * uf76::pi * 1000.0 * i / fs), 0.0 }; c.processFrame (x, 1); }
        const double g0 = c.getGainReductionDb();
        double g100 = 0, g1000 = 0, g8000 = 0;
        for (int i = 0; i < (int) (8.0 * fs); ++i)
        {
            double x[2] = { 0.0, 0.0 }; c.processFrame (x, 1);
            if (i == (int) (0.1 * fs)) g100 = c.getGainReductionDb();
            if (i == (int) (1.0 * fs)) g1000 = c.getGainReductionDb();
        }
        g8000 = c.getGainReductionDb();
        std::printf ("release: GR end of burst %.1f, +0.1 s %.1f, +1 s %.1f, +8 s %.2f dB\n", g0, g100, g1000, g8000);
        CHECK (g0 > 6.0, "burst compresses");
        CHECK (g100 < g0 * 0.8 && g100 > g0 * 0.25, "fast recovery stage");
        CHECK (g1000 > 0.5 && g1000 < g100, "slow tail still present after 1 s");
        CHECK (g8000 < 1.0, "recovers within seconds");
    }

    // 5. Stereo link: quiet side follows the loud side only when linked
    {
        auto run = [] (bool linked)
        {
            uf76::Params p; p.link = linked; p.inputDb = 6.0;
            uf76::OpticalCompressor c; c.setTarget (p); c.prepare (fs);
            for (int i = 0; i < (int) (4.0 * fs); ++i)
            {
                const double s = std::sin (2 * uf76::pi * 1000.0 * i / fs);
                double x[2] = { 0.5 * s, 0.01 * s };
                c.processFrame (x, 2);
            }
            return c.getChannelReductionDb (1);
        };
        std::printf ("quiet channel GR linked=%.2f unlinked=%.2f dB\n", run (true), run (false));
        CHECK (run (true) > 3.0, "linked: quiet channel follows");
        CHECK (run (false) < 0.5, "unlinked: quiet channel untouched");
    }

    // 6. Colour adds even harmonics; silence stays silent; bypass is unity; bounded
    {
        auto secondHarm = [] (double color)
        {
            uf76::Params p; p.color = color; p.inputDb = 0.0; p.ratioIndex = 0;
            uf76::OpticalCompressor c; c.setTarget (p); c.prepare (fs);
            std::vector<double> out;
            for (int i = 0; i < (int) fs; ++i)
            {
                double x[2] = { 0.4 * std::sin (2 * uf76::pi * 1000.0 * i / fs), 0.0 };
                c.processFrame (x, 1);
                if (i >= (int) fs / 2) out.push_back (x[0]);
            }
            return harmonic (out, 2000.0) / harmonic (out, 1000.0);
        };
        const double h0 = secondHarm (0.0), h1 = secondHarm (1.0);
        std::printf ("2nd/1st harmonic: color 0 = %.5f, color 1 = %.5f\n", h0, h1);
        CHECK (h1 > 5.0 * h0 && h1 > 0.002, "colour adds 2nd harmonic");

        uf76::Params p; uf76::OpticalCompressor c; c.setTarget (p); c.prepare (fs);
        double peak = 0;
        for (int i = 0; i < (int) fs; ++i) { double x[2] = { 0.0, 0.0 }; c.processFrame (x, 2); peak = std::max (peak, std::abs (x[0])); }
        CHECK (peak == 0.0, "silence stays silent");

        p.active = false; uf76::OpticalCompressor b; b.setTarget (p); b.prepare (fs);
        double err = 0;
        for (int i = 0; i < (int) fs; ++i)
        {
            const double in = 0.7 * std::sin (2 * uf76::pi * 440.0 * i / fs);
            double x[2] = { in, 0.0 }; b.processFrame (x, 1);
            err = std::max (err, std::abs (x[0] - in));
        }
        CHECK (err < 1e-6, "bypass passes input unchanged");

        p.active = true; p.inputDb = 24.0; p.outputDb = 24.0; uf76::OpticalCompressor h; h.setTarget (p); h.prepare (fs);
        bool ok = true;
        for (int i = 0; i < (int) fs; ++i)
        { double x[2] = { std::sin (0.3 * i), std::sin (0.7 * i) }; h.processFrame (x, 2); ok = ok && std::isfinite (x[0]) && std::isfinite (x[1]) && std::abs (x[0]) < 100.0; }
        CHECK (ok, "finite and bounded at extreme settings");
    }

    std::printf (failures ? "%d FAILURES\n" : "All DSP tests passed\n", failures);
    return failures ? 1 : 0;
}

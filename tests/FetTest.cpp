// JUCE-free checks for the two FET circuits of The Black and Blue, and for the optical one staying exactly as it was.
#include "FetComp.h"
#include <cstdio>
#include <vector>
using namespace uf76;

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf ("FAIL: %s\n", msg); ++failures; } } while (0)
static const double fs = 48000.0;
static const char* names[] = { "black", "blue", "opto" };

static double sine (double f, int i) { return std::sin (2.0 * pi * f * i / fs); }

static Params flat (double inputDb = 0.0)
{ Params p; p.inputDb = inputDb; p.outputDb = 0.0; p.attack = 0.5; p.release = 0.5; p.ratioIndex = 0; p.color = 0.5; return p; }

static double harmonic (const std::vector<double>& x, double f)
{
    double re = 0, im = 0;
    for (size_t n = 0; n < x.size(); ++n) { const double w = 2.0 * pi * f * (double) n / fs; re += x[n] * std::cos (w); im -= x[n] * std::sin (w); }
    return std::sqrt (re * re + im * im) * 2.0 / (double) x.size();
}

// the last second of a steady tone
static std::vector<double> tone (int model, Params p, double amp, double f, bool all = false, double* gr = nullptr)
{
    BlackAndBlue c; c.setTarget (p, { model, all }); c.prepare (fs);
    std::vector<double> out;
    for (int i = 0; i < (int) (4 * fs); ++i)
    { double x[2] = { amp * sine (f, i), 0.0 }; c.processFrame (x, 1); if (i >= (int) (3 * fs)) out.push_back (x[0]); }
    if (gr) *gr = c.getGainReductionDb();
    return out;
}

static double thd (const std::vector<double>& y, double f, double* h2 = nullptr, double* h3 = nullptr)
{
    const double h1 = harmonic (y, f); double sum = 0;
    for (int k = 2; k <= 9; ++k) { const double h = harmonic (y, f * k) / h1; sum += h * h; if (k == 2 && h2) *h2 = h; if (k == 3 && h3) *h3 = h; }
    return std::sqrt (sum);
}

int main()
{
    for (int m : { (int) modelBlack, (int) modelBlue })
    {
        std::printf ("--- %s\n", names[m]);
        // 1. Quiet signals pass at unity gain, flat from 30 Hz to 18 kHz
        const double ref = harmonic (tone (m, flat(), 0.01, 1000.0), 1000.0) / 0.01;
        for (double f : { 30.0, 100.0, 5000.0, 18000.0 })
        {
            const double db = 20.0 * std::log10 (harmonic (tone (m, flat(), 0.01, f), f) / 0.01);
            CHECK (std::abs (db) < 0.6, "quiet signal passes flat at unity");
            std::printf ("%6.0f Hz %+.2f dB\n", f, db);
        }
        CHECK (std::abs (20.0 * std::log10 (ref)) < 0.1, "unity gain at 1 kHz");

        // 2. The measured slope of a steady tone matches each ratio
        for (int r = 0; r < 4; ++r)
        {
            auto p = flat(); p.ratioIndex = r;
            const double a = harmonic (tone (m, p, 0.32, 1000.0), 1000.0), b = harmonic (tone (m, p, 0.64, 1000.0), 1000.0);
            const double slope = 20.0 * std::log10 (2.0) / (20.0 * std::log10 (b / a));
            std::printf ("ratio %2.0f:1 measures %.1f:1\n", ratioValue (r), slope);
            CHECK (slope > 0.75 * ratioValue (r) && slope < 1.35 * ratioValue (r), "measured ratio");
        }

        // 3. Attack 20 to 800 us and release 50 ms to 1.1 s at the ends of the knobs
        for (double knob : { 0.0, 1.0 })
        {
            auto p = flat (12.0); p.attack = knob; p.release = knob; p.ratioIndex = 1;
            FetCompressor c; c.setTarget (p, { m, false }); c.prepare (fs);
            for (int i = 0; i < 4800; ++i) { double x[2] = {}; c.processFrame (x, 1); }
            const double full = fetReductionDb (20.0 * std::log10 (0.2 * dbToLin (12.0)), fetVoice (m), 1, false);
            int n = 0; while (c.getGainReductionDb() < 0.632 * full && n < 48000) { double x[2] = { 0.2, 0.0 }; c.processFrame (x, 1); ++n; }
            for (int i = 0; i < 480; ++i) { double x[2] = { 0.2, 0.0 }; c.processFrame (x, 1); }
            const double g0 = c.getGainReductionDb();
            int k = 0; while (c.getGainReductionDb() > 0.368 * g0 && k < 240000) { double x[2] = {}; c.processFrame (x, 1); ++k; }
            std::printf ("knobs at %.0f: attack %.0f us, release %.0f ms\n", knob * 10, 1e6 * n / fs, 1e3 * k / fs);
            const double wantA = fetAttackSeconds (knob), wantR = fetReleaseSeconds (knob);
            CHECK (std::abs (n / fs - wantA) < 0.35 * wantA + 2.5 / fs, "attack time");
            CHECK (std::abs (k / fs - wantR) < 0.35 * wantR, "release time");
        }

        // 4. Program-dependent release: slower after a long passage than after a short burst
        {
            auto left = [m] (double seconds)
            {
                auto p = flat (12.0); p.release = 0.8;
                FetCompressor c; c.setTarget (p, { m, false }); c.prepare (fs);
                for (int i = 0; i < (int) (seconds * fs); ++i) { double x[2] = { 0.3 * sine (1000.0, i), 0.0 }; c.processFrame (x, 1); }
                const double g0 = c.getGainReductionDb();
                for (int i = 0; i < (int) (0.3 * fs); ++i) { double x[2] = {}; c.processFrame (x, 1); }
                return c.getGainReductionDb() / g0;
            };
            const double brief = left (0.03), lengthy = left (3.0);
            std::printf ("reduction left after 0.3 s: %.0f%% after a burst, %.0f%% after 3 s\n", 100 * brief, 100 * lengthy);
            CHECK (lengthy > brief + 0.05, "release depends on the programme");
        }
    }

    // 5. The blue circuit distorts more than the black one, mostly 2nd harmonic; colour 0 is cleaner; all buttons is dirtier
    {
        double t[2], h2[2], h3[2], ta[2];
        for (int m = 0; m < 2; ++m)
        {
            auto p = flat (6.0); p.release = 0.0; double gr;      // slowest release, as the hardware's distortion was specified
            t[m] = thd (tone (m, p, 0.3, 1000.0, false, &gr), 1000.0, &h2[m], &h3[m]);
            ta[m] = thd (tone (m, p, 0.3, 1000.0, true), 1000.0);
            p.color = 0.0; const double t0 = thd (tone (m, p, 0.3, 1000.0), 1000.0);
            std::printf ("%-5s THD at %.1f dB reduction: %.2f%% (2nd %.2f%%, 3rd %.2f%%), colour 0 %.2f%%, all buttons %.2f%%\n",
                         names[m], gr, 100 * t[m], 100 * h2[m], 100 * h3[m], 100 * t0, 100 * ta[m]);
            CHECK (t0 < t[m], "colour 0 is cleaner"); CHECK (ta[m] > 1.5 * t[m], "all buttons distorts more");
        }
        CHECK (t[modelBlack] < 0.005, "black stays under 0.5% THD while limiting");
        CHECK (t[modelBlue] > 2.0 * t[modelBlack] && h2[modelBlue] > 1.5 * h3[modelBlue], "blue is richer, with mostly 2nd harmonic");
    }

    // 6. Colour only: no reduction, but the circuit is still heard. Link. Silence. Bypass. Extremes.
    for (int m = 0; m < 3; ++m)
    {
        auto p = flat (6.0); p.compress = false; double gr;
        const auto y = tone (m, p, 0.3, 1000.0, false, &gr);
        CHECK (gr < 1e-6, "colour only: no gain reduction"); CHECK (thd (y, 1000.0) > 1e-4, "colour only: the circuit still colours");

        p = flat (24.0); p.outputDb = 24.0;
        BlackAndBlue c; c.setTarget (p, { m, true }); c.prepare (fs); bool ok = true;
        for (int i = 0; i < (int) fs; ++i)
        {
            if (i % 2000 == 0) c.setTarget (p, { (m + i / 2000) % 3, i % 4000 == 0 });
            double x[2] = { std::sin (0.3 * i), std::sin (0.7 * i) }; c.processFrame (x, 2);
            ok = ok && std::isfinite (x[0]) && std::isfinite (x[1]) && std::abs (x[0]) < 100.0;
        }
        CHECK (ok, "finite at extreme settings while the circuit is switched");

        BlackAndBlue q; q.setTarget (flat(), { m, false }); q.prepare (fs); double peak = 0;
        for (int i = 0; i < (int) fs; ++i) { double x[2] = {}; q.processFrame (x, 2); peak = std::max ({ peak, std::abs (x[0]), std::abs (x[1]) }); }
        CHECK (peak == 0.0, "silence stays silent");

        p = flat(); p.active = false; BlackAndBlue b; b.setTarget (p, { m, false }); b.prepare (fs); double err = 0;
        for (int i = 0; i < (int) fs; ++i) { const double in = 0.7 * sine (440.0, i); double x[2] = { in, 0.0 }; b.processFrame (x, 1); err = std::max (err, std::abs (x[0] - in)); }
        CHECK (err < 1e-9, "bypass passes the input unchanged");
    }
    for (bool linked : { true, false })
    {
        auto p = flat (6.0); p.link = linked; FetCompressor c; c.setTarget (p, {}); c.prepare (fs);
        for (int i = 0; i < (int) fs; ++i) { double x[2] = { 0.5 * sine (1000.0, i), 0.01 * sine (1000.0, i) }; c.processFrame (x, 2); }
        CHECK (linked ? c.getChannelReductionDb (1) > 3.0 : c.getChannelReductionDb (1) < 0.01, "stereo link");
    }

    // 7. Switching circuits does not click: no step larger than the tone itself makes
    {
        BlackAndBlue c; auto p = flat(); c.setTarget (p, { modelBlack, false }); c.prepare (fs); double last = 0, biggest = 0;
        for (int i = 0; i < (int) (2 * fs); ++i)
        {
            if (i % 9600 == 0) c.setTarget (p, { i / 9600 % 3, false });
            double x[2] = { 0.1 * sine (200.0, i), 0.0 }; c.processFrame (x, 1); biggest = std::max (biggest, std::abs (x[0] - last)); last = x[0];
        }
        std::printf ("largest step while switching %.5f (the tone alone %.5f)\n", biggest, 0.1 * 2 * pi * 200 / fs);
        CHECK (biggest < 1.5 * 0.1 * 2 * pi * 200 / fs, "switching is click-free");
    }

    // 8. The optical circuit is untouched: sample for sample what uF76 made
    {
        Params p; p.inputDb = 12.0; BlackAndBlue c; c.setTarget (p, { modelOpto, false }); c.prepare (fs);
        OpticalCompressor o; o.setTarget (p); o.prepare (fs); double err = 0;
        for (int i = 0; i < (int) fs; ++i)
        { double x[2] = { 0.5 * sine (220.0, i), 0.2 * sine (330.0, i) }, y[2] = { x[0], x[1] }; c.processFrame (x, 2); o.processFrame (y, 2); err = std::max ({ err, std::abs (x[0] - y[0]), std::abs (x[1] - y[1]) }); }
        CHECK (err == 0.0, "opto is identical to uF76");
    }

    // 9. Aliasing: a hot 5 kHz tone, everything that is not a harmonic
    for (int m = 0; m < 2; ++m)
    {
        auto p = flat (6.0); p.release = 0.0; const double f = 5003.0; const auto y = tone (m, p, 0.3, f);
        double total = 0; for (double v : y) total += v * v; total = 2.0 * total / (double) y.size();
        for (int k = 1; k * f < fs / 2; ++k) { const double h = harmonic (y, k * f); total -= h * h; }
        const double db = 10.0 * std::log10 (std::max (total, 1e-20) / std::pow (harmonic (y, f), 2));
        std::printf ("%-5s not harmonic at 5 kHz: %.0f dB\n", names[m], db); CHECK (db < -60.0, "aliasing");
    }

    std::printf (failures ? "%d FAILURES\n" : "All FET tests passed\n", failures);
    return failures ? 1 : 0;
}

#pragma once
// ---------------------------------------------------------------------------
//  OpticalComp.h  -  optical (photocell) leveling compressor
//
//  JUCE-free so it can be unit-tested with a plain compiler.
//
//  The compression element is modelled on the schematic's photoconductive
//  cell: a light source (driven by the sidechain) lowers the cell resistance,
//  which shunts the signal through the series resistors R6 + R7.
//
//    input gain -> level detector -> static curve (ratio, soft knee)
//               -> "light" needed -> two-stage cell dynamics (attack / release,
//                  fast part plus a slow program-dependent tail)
//               -> photocell attenuator -> tube-style colour -> output gain
//
//  Everything is double precision; samples are in full-scale units.
// ---------------------------------------------------------------------------

#include <algorithm>
#include <cmath>
#include "Adaa.h"

namespace uf76
{
    // tanh(u + b) - tanh(b): the colour stage's biased curve, shifted so 0 in gives exactly 0 out (silence stays silent)
    struct BiasedTanh
    {
        double b = 0.0, tb = 0.0;
        void set (double bias) { b = bias; tb = std::tanh (bias); }
        double f  (double u) const { return std::tanh (u + b) - tb; }
        double F1 (double u) const { return ufx::adaa::logCosh (u + b) - tb * u; }
        double F2 (double u) const { return ufx::adaa::logCoshIntegral (u + b) - 0.5 * tb * u * u; }
    };
}

namespace uf76
{
constexpr double pi = 3.14159265358979323846;

namespace parts
{
    constexpr double R6 = 68.0e3, R7 = 2.7e3;            // series resistors ahead of the cell
    constexpr double seriesR  = R6 + R7;
    constexpr double cellDark = 1.0 / 5.0e6;             // cell conductance with no light
    constexpr double cellMax  = 1.0 / 700.0;             // cell conductance at full light (~40 dB max reduction)
    constexpr double cellGamma = 1.6;                    // light -> conductance curve
    constexpr double thresholdDb = -20.0;                // detector level where compression starts
    constexpr double kneeDb = 10.0;                      // soft knee width
    constexpr double satHeadroom = 4.0;                  // colour stage headroom (full-scale units)
}

inline double dbToLin (double db) { return std::exp (db * 0.11512925464970229); }

struct Params
{
    double inputDb = 6.0, outputDb = 0.0;
    double attack = 0.5, release = 0.5;    // 0..1, higher = faster
    int    ratioIndex = 0;                 // 0..3 = 4:1, 8:1, 12:1, 20:1
    double color = 0.3;                    // 0..1
    bool   link = true;
    bool   active = true;
    bool   compress = true;                // off: the signal still runs through the circuit, for its sound alone
};

inline double ratioValue (int index)
{
    static const double r[] = { 4.0, 8.0, 12.0, 20.0 };
    return r[std::clamp (index, 0, 3)];
}

// Static curve: gain reduction in dB (>= 0) for a detector level in dB.
inline double staticReductionDb (double levelDb, double ratio)
{
    using namespace parts;
    const double over = levelDb - thresholdDb;
    double soft = 0.0;
    if (over >= 0.5 * kneeDb)       soft = over;
    else if (over > -0.5 * kneeDb) { const double t = over + 0.5 * kneeDb; soft = t * t / (2.0 * kneeDb); }
    return (1.0 - 1.0 / ratio) * soft;
}

// Photocell attenuator: light 0..1 -> linear gain (1 with no light)
inline double cellGain (double light)
{
    using namespace parts;
    const double g = cellDark + (cellMax - cellDark) * std::pow (std::max (light, 0.0), cellGamma);
    return (1.0 + seriesR * cellDark) / (1.0 + seriesR * g);
}

// Inverse of cellGain: light needed for a given reduction in dB.
inline double lightForReductionDb (double grDb)
{
    using namespace parts;
    if (grDb <= 0.0) return 0.0;
    const double grLin = dbToLin (grDb);
    const double g = (grLin * (1.0 + seriesR * cellDark) - 1.0) / seriesR;
    const double x = (g - cellDark) / (cellMax - cellDark);
    return std::clamp (std::pow (std::max (x, 0.0), 1.0 / cellGamma), 0.0, 1.0);
}

class OpticalCompressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        aDet = coef (0.005);
        reset();
        current = target;
        mix = target.active ? 1.0 : 0.0;
        counter = 0;
        updateControls (true);
    }

    void reset()
    {
        for (auto& c : ch) c = ChannelState {};
        for (auto& sh : sat) sh.reset();
        grDb = 0.0; chGrDb[0] = chGrDb[1] = 0.0;
    }

    void setTarget (const Params& p) { target = p; }

    // One frame of samples (n = 1 or 2 channels), processed in place.
    void processFrame (double* x, int n)
    {
        if ((counter++ & 31) == 0) updateControls (false);

        double xs[2] = { 0.0, 0.0 };
        for (int c = 0; c < n; ++c)
        {
            xs[c] = x[c] * inGain;
            ch[c].ms += (xs[c] * xs[c] - ch[c].ms) * aDet;
        }
        const double linkedMs = n > 1 ? std::max (ch[0].ms, ch[1].ms) : ch[0].ms;

        double worst = 0.0;
        for (int c = 0; c < n; ++c)
        {
            auto& s = ch[c];
            const double ms = current.link ? linkedMs : s.ms;
            const double levelDb = 10.0 * std::log10 (ms + 1.0e-12);
            const double wanted = current.compress ? lightForReductionDb (staticReductionDb (levelDb, ratio)) : 0.0;

            // fast stage follows the wanted light, slow stage remembers how long we've been compressing
            s.fast += (wanted - s.fast) * (wanted > s.fast ? aAttack : aRelFast);
            s.slow += (s.fast - s.slow) * (s.fast > s.slow ? aSlowUp : aSlowDown);
            const double light = s.fast * (1.0 - slowWeight) + s.slow * slowWeight;

            const double gain = cellGain (light);
            chGrDb[c] = -20.0 * std::log10 (gain);
            worst = std::max (worst, chGrDb[c]);

            double y = xs[c] * gain;
            // output-stage saturation, alias-suppressed without oversampling (second-order ADAA, see Adaa.h)
            y = parts::satHeadroom * sat[c].process (satK * y / parts::satHeadroom) / satK;
            y *= outGain;

            x[c] = mix * y + (1.0 - mix) * x[c];
        }
        grDb = worst;
    }

    double getGainReductionDb() const { return grDb; }
    double getChannelReductionDb (int c) const { return chGrDb[std::clamp (c, 0, 1)]; }

private:
    struct ChannelState { double ms = 0.0, fast = 0.0, slow = 0.0; };

    double coef (double tau) const { return 1.0 - std::exp (-1.0 / (tau * fs)); }

    void updateControls (bool snap)
    {
        const double s = snap ? 1.0 : 0.25;
        current.inputDb  += (target.inputDb  - current.inputDb)  * s;
        current.outputDb += (target.outputDb - current.outputDb) * s;
        current.attack   += (target.attack   - current.attack)   * s;
        current.release  += (target.release  - current.release)  * s;
        current.color    += (target.color    - current.color)    * s;
        current.ratioIndex = target.ratioIndex;
        current.link = target.link;
        current.active = target.active;
        current.compress = target.compress;
        mix += ((target.active ? 1.0 : 0.0) - mix) * s;

        inGain  = dbToLin (current.inputDb);
        outGain = dbToLin (current.outputDb);
        ratio   = ratioValue (current.ratioIndex);

        satK = 1.0 + 1.5 * current.color;
        satBias = 0.12 * current.color;
        satBiasOffset = std::tanh (satBias);
        for (auto& sh : sat)
            if (sh.curve.b != satBias) { sh.curve.set (satBias); sh.curveChanged(); }

        // timing: attack ~2-40 ms; release fast stage ~25-250 ms, slow tail ~1.5-6 s
        aAttack   = coef (0.040 * std::pow (0.04, current.attack));
        aRelFast  = coef (0.250 * std::pow (0.10, current.release));
        aSlowUp   = coef (0.8);
        aSlowDown = coef (6.0 * std::pow (0.25, current.release));
    }

    double fs = 48000.0;
    Params target, current;
    ChannelState ch[2];
    ufx::adaa::Shaper<BiasedTanh> sat[2];
    int counter = 0;
    double mix = 1.0;
    double inGain = 1.0, outGain = 1.0, ratio = 4.0;
    double satK = 1.0, satBias = 0.0, satBiasOffset = 0.0;
    double aDet = 0.01, aAttack = 0.01, aRelFast = 0.001, aSlowUp = 0.0001, aSlowDown = 0.0001;
    static constexpr double slowWeight = 0.40;
    double grDb = 0.0, chGrDb[2] = { 0.0, 0.0 };
};

} // namespace uf76

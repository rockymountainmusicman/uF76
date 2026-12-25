#pragma once
// ---------------------------------------------------------------------------
//  FetComp.h  -  the two FET limiting amplifiers of The Black and Blue
//
//  JUCE-free so it can be unit-tested with a plain compiler.
//
//  A field-effect transistor works as a voltage-controlled resistor at the bottom of a divider. One signal path, two
//  sets of values (docs/circuit-notes.md says which are published facts and which were chosen by us):
//
//    input gain -> input amplifier -> FET divider -> output gain -> class A line amplifier -> output transformer
//                                        ^
//                 peak detector -> ratio, attack, release (a fast stage and a slow, program-dependent one)
//
//    Blue   the first circuit (1967): FET input stage and no noise-reduction circuit around the gain FET, so it adds more
//           2nd harmonic, and more the harder it compresses
//    Black  the later low-noise circuit (1970s): half of the FET's drain signal is fed to its gate, which cancels most of
//           that 2nd harmonic; bipolar input stage with more headroom; a sharper knee
//
//  The hardware's detector listens after the FET (feedback). With a control law that is linear in dB, that loop has an
//  exact feed-forward equivalent, used here: it needs no one-sample delay, so it stays stable at a 20 us attack.
//  Everything is double precision; samples are in full-scale units.
// ---------------------------------------------------------------------------

#include "OpticalComp.h"

namespace uf76
{
enum Model { modelBlack = 0, modelBlue = 1, modelOpto = 2 };

struct FetVoice
{
    double thresholdDb, kneeDb;           // detector peak level (dBFS) where 4:1 starts
    double inPos, inNeg;                  // input amplifier headroom each way
    double cell2, cell3;                  // 2nd and 3rd order distortion of the gain FET at full conduction
    double ampLimit, ampBias;             // line amplifier headroom and asymmetry
    double slowShare, slowUp, slowDown;   // program-dependent release: its share, and its rise and fall in seconds
    double lowCutHz;                      // output transformer
};

inline const FetVoice& fetVoice (int model)
{
    static const FetVoice black { -16.0, 3.0, 5.0, 5.0, 0.030, 0.12, 2.0, 0.03, 0.45, 0.35, 1.2, 4.0 };
    static const FetVoice blue  { -16.0, 7.0, 3.4, 2.5, 0.260, 0.05, 1.4, 0.12, 0.30, 0.80, 0.6, 8.0 };
    return model == modelBlue ? blue : black;
}

struct FetParams
{
    int    model = modelBlack;
    bool   allButtons = false;            // every ratio button pushed in at once
};

// Gain reduction in dB (>= 0) for a peak level in dB. Higher ratios start a little later, as on the hardware.
inline double fetReductionDb (double levelDb, const FetVoice& v, int ratioIndex, bool allButtons)
{
    const double ratio = allButtons ? 15.0 : ratioValue (ratioIndex);
    const double knee  = allButtons ? 14.0 : v.kneeDb;
    const double over  = levelDb - (v.thresholdDb + (allButtons ? 0.0 : (double) std::clamp (ratioIndex, 0, 3)));
    double soft = 0.0;
    if (over >= 0.5 * knee)       soft = over;
    else if (over > -0.5 * knee) { const double t = over + 0.5 * knee; soft = t * t / (2.0 * knee); }
    return (1.0 - 1.0 / ratio) * soft;
}

inline double fetAttackSeconds (double knob)  { return 800.0e-6 * std::pow (0.025, std::clamp (knob, 0.0, 1.0)); }          // 800 to 20 us
inline double fetReleaseSeconds (double knob) { return 1.1 * std::pow (0.05 / 1.1, std::clamp (knob, 0.0, 1.0)); }          // 1.1 s to 50 ms

class FetCompressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        busySamples = (int) (0.03 * fs);
        current = target; fet = fetTarget;
        mix = target.active ? 1.0 : 0.0;
        counter = 0;
        updateControls (true);
        reset();
    }

    void reset()
    {
        for (auto& c : ch) { c.g = c.slow = c.lowX = c.lowY = 0.0; c.busy = 0; c.in.reset(); c.cell.reset(); c.amp.reset(); }
        grDb = 0.0; chGrDb[0] = chGrDb[1] = 0.0;
    }

    void setTarget (const Params& p, const FetParams& f) { target = p; fetTarget = f; }

    void processFrame (double* x, int n)
    {
        if ((counter++ & 31) == 0) updateControls (false);
        const auto& v = fetVoice (fet.model);

        double xs[2] = { 0.0, 0.0 };
        for (int c = 0; c < n; ++c) xs[c] = ch[c].in.process (x[c] * inGain);
        const double loudest = n > 1 ? std::max (std::abs (xs[0]), std::abs (xs[1])) : std::abs (xs[0]);

        double worst = 0.0;
        for (int c = 0; c < n; ++c)
        {
            auto& s = ch[c];
            const double level = current.link ? loudest : std::abs (xs[c]);
            const double wanted = current.compress && level > 1.0e-4
                                      ? fetReductionDb (20.0 * std::log10 (level), v, current.ratioIndex, fet.allButtons) : 0.0;

            // the slow stage holds part of the reduction up after long passages, and lets go quickly after a short peak
            if (wanted > s.g) { s.g += (wanted - s.g) * aAttack; s.busy = busySamples; }
            else s.g += (std::max (wanted, std::min (s.g, s.slow * v.slowShare)) - s.g) * aRelease;
            // (it charges only while peaks keep arriving, 30 ms at a time)
            const bool charging = s.busy > 0 && s.g > s.slow;
            if (s.busy > 0) --s.busy;
            s.slow += ((charging ? s.g : 0.0) - s.slow) * (charging ? aSlowUp : s.busy > 0 ? 0.0 : aSlowDown);

            const double gain = dbToLin (-s.g);
            chGrDb[c] = s.g;
            worst = std::max (worst, s.g);

            double y = xs[c] * gain;
            y += s.cell.process (y) * (1.0 - gain) * cellAmount;          // the FET bends the signal as far as it conducts
            y = s.amp.process (y * outGain * ampIn) * ampOut;
            s.lowY = lowCoef * (s.lowY + y - s.lowX); s.lowX = y;         // the transformer passes no DC
            x[c] = mix * s.lowY + (1.0 - mix) * x[c];
        }
        grDb = worst;
    }

    double getGainReductionDb() const { return grDb; }
    double getChannelReductionDb (int c) const { return chGrDb[std::clamp (c, 0, 1)]; }

private:
    struct ChannelState
    {
        double g = 0.0, slow = 0.0, lowX = 0.0, lowY = 0.0;
        int busy = 0;
        ufx::adaa::Shaper<ufx::adaa::AsymSoftLimit> in;
        ufx::adaa::Shaper<ufx::adaa::PolyColour> cell;
        ufx::adaa::Shaper<BiasedTanh> amp;
    };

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
        current.compress = target.compress;
        mix += ((target.active ? 1.0 : 0.0) - mix) * s;
        const bool newModel = snap || fet.model != fetTarget.model;
        fet = fetTarget;
        const auto& v = fetVoice (fet.model);

        inGain  = dbToLin (current.inputDb);
        outGain = dbToLin (current.outputDb);

        // Colour 5 is the circuit as modelled, 0 leaves only the clipping, 10 is about two and a half times as much
        const double colour = std::pow (2.0 * std::max (current.color, 0.0), 1.3);
        cellAmount = colour * (fet.allButtons ? 6.0 : 1.0);
        const double bias = (v.ampBias + (fet.allButtons ? 0.15 : 0.0)) * colour;
        const double limit = v.ampLimit / (0.7 + 0.3 * colour);
        const double slope = 1.0 - std::tanh (bias) * std::tanh (bias);   // unity gain for small signals
        ampIn = 1.0 / limit; ampOut = limit / slope;

        for (auto& c : ch)
        {
            if (newModel)
            {
                c.in.curve.P = v.inPos; c.in.curve.N = v.inNeg; c.in.curveChanged();
                c.cell.curve.a = v.cell2; c.cell.curve.b = v.cell3; c.cell.curve.lim = 1.0; c.cell.curveChanged();
            }
            if (newModel || std::abs (c.amp.curve.b - bias) > 1.0e-9) { c.amp.curve.set (bias); c.amp.curveChanged(); }
        }

        // all buttons in: the bias shifts, so the attack lags behind the peak and the release comes back faster
        const double attack = fetAttackSeconds (current.attack);
        aAttack   = coef (fet.allButtons ? 3.0 * attack + 0.5e-3 : attack);
        aRelease  = coef (fetReleaseSeconds (current.release) * (fet.allButtons ? 0.6 : 1.0));
        aSlowUp   = coef (v.slowUp);
        aSlowDown = coef (v.slowDown);
        lowCoef   = std::exp (-2.0 * pi * v.lowCutHz / fs);
    }

    double fs = 48000.0;
    Params target, current;
    FetParams fetTarget, fet;
    ChannelState ch[2];
    int counter = 0, busySamples = 1440;
    double mix = 1.0, inGain = 1.0, outGain = 1.0, cellAmount = 1.0, ampIn = 1.0, ampOut = 1.0, lowCoef = 1.0;
    double aAttack = 0.5, aRelease = 0.001, aSlowUp = 0.0001, aSlowDown = 0.0001;
    double grDb = 0.0, chGrDb[2] = { 0.0, 0.0 };
};

// All three circuits behind one set of controls. A change of circuit dips the sound for 10 ms, so it never clicks.
class BlackAndBlue
{
public:
    void prepare (double sampleRate)
    {
        step = 1.0 / (0.005 * sampleRate); fade = 1.0; model = fetTarget.model;
        sendTargets(); opto.prepare (sampleRate); fet.prepare (sampleRate); fs = sampleRate;
    }

    void setTarget (const Params& p, const FetParams& f)
    {
        target = p; fetTarget = f;
        sendTargets();
    }

    void processFrame (double* x, int n)
    {
        if (model != fetTarget.model)
        {
            fade -= step;
            if (fade <= 0.0)
            {
                fade = 0.0; model = fetTarget.model; sendTargets();
                if (model == modelOpto) opto.prepare (fs); else fet.prepare (fs);
            }
        }
        else if (fade < 1.0) fade = std::min (1.0, fade + step);

        if (model == modelOpto) opto.processFrame (x, n); else fet.processFrame (x, n);
        if (fade < 1.0) for (int c = 0; c < n; ++c) x[c] *= fade;
    }

    double getGainReductionDb() const { return model == modelOpto ? opto.getGainReductionDb() : fet.getGainReductionDb(); }

private:
    void sendTargets()
    {
        opto.setTarget (target);
        auto f = fetTarget; f.model = model == modelOpto ? modelBlack : model;      // the circuit changes when the fade is down
        fet.setTarget (target, f);
    }

    OpticalCompressor opto;
    FetCompressor fet;
    Params target;
    FetParams fetTarget;
    int model = modelBlack;
    double fs = 48000.0, fade = 1.0, step = 0.01;
};

} // namespace uf76

# Circuit notes

## The Black and The Blue (`Source/dsp/FetComp.h`)

**Published facts used** (Universal Audio's revision history and 1176LN manual):

- Both: the gain FET is the lower half of a voltage divider; fixed threshold; ratios 4, 8, 12 and 20; attack 20 to 800 us; release
  50 ms to 1.1 s, slower after sustained signals; class A line amplifier into an output transformer.
- Blue (revisions A and AB): FET input stage, no low-noise circuit, more distortion.
- Black (revisions C to E): the low-noise circuit keeps the gain FET in its linear range; bipolar input stage; under 0.5% THD while
  limiting at the slowest release. Its program dependency differs from the blue one's.

**Our choices, not measurements of a real unit** (the `fetVoice` table): the exact amount and mix of harmonics, amplifier headroom,
knee widths, thresholds, how much of the release is slow and how slow, everything about All (ratio 15:1, a wide knee, a late attack,
six times the FET distortion) and the transformer, which is only a low cut. Noise is not modelled.

**Measured from the model** (`tests/FetTest.cpp`, 1 kHz, 8.6 dB reduction, slowest release):

| | THD | 2nd | 3rd | THD with All |
|---|---|---|---|---|
| Black | 0.32% | 0.05% | 0.31% | 0.7% |
| Blue | 1.24% | 1.06% | 0.63% | 8.2% |

At 48 kHz the shortest attack is two samples (42 us). A real unit's detector listens after the FET; the model uses the exact
feed-forward equivalent, which needs no delay in the loop.

## Opto (`Source/dsp/OpticalComp.h`), the circuit of uF76

Source: a published schematic (not included here), a vintage tube optical leveling amplifier. The signal runs through a photoconductive cell that is lit by an electroluminescent panel. A sidechain amplifier drives the light from the output level. The plugin takes the compression behaviour from that circuit.

The control set (Input, Output, Attack, Release, Ratio, Meter) follows a FET-style limiter front panel. An optical cell has no true attack, release or ratio controls, so those are mapped onto the optical model, as described below. The window design is original and is not a copy of any hardware faceplate. This plugin is an independent model and is not affiliated with or endorsed by any manufacturer.

## Signal path

| Stage | Schematic parts | Model (`Source/dsp/OpticalComp.h`) |
|---|---|---|
| Gain into the cell | gain pot R1, input transformer | **Input** knob, -12 to +24 dB |
| Sidechain detector | rectifier / gain reduction amplifier | RMS-style detector, 5 ms, relative to a fixed -20 dB threshold |
| Static curve | limit/compress response (R37) | **Ratio** 4:1, 8:1, 12:1, 20:1 with a 10 dB soft knee |
| Light and photocell | T4A electroluminescent panel and photoconductive cell | `cellGain()`: cell conductance from light, shunting through R6 + R7 (70.7k), about 40 dB maximum reduction |
| Cell dynamics | cell lag | fast stage plus slow stage (below) |
| Tube amp and transformers | V1A/V1B, V2A/V2B, T1, T2 | **Colour**: mild asymmetric saturation with bias for even harmonics |
| Output | output attenuator / amplifier | **Output** knob, -24 to +24 dB |
| Metering | VU meter and selector | GR, output peak, or off |

## Timing

The light drive goes through two stages, which is what gives an optical cell its program-dependent feel:

- **Fast stage:** follows the target light. Attack runs from about 40 ms (knob at 0) to about 2 ms (knob at 10). Release runs from about 250 ms to about 25 ms.
- **Slow stage:** follows the fast stage, rising over about 0.8 s and falling over about 1.5 to 6 s depending on Release. It supplies 40% of the light. A short transient barely charges it, so it recovers quickly. A long passage of compression leaves a slow tail of gain recovery.

## Assumptions to verify

1. **Control mapping.** Ratio is implemented as a feed-forward static curve. A real optical circuit gets its ratio from sidechain gain and the cell law, and the Attack/Release knobs scale the cell timing. This is a design choice rather than a read of the schematic.
2. **Timing constants** (attack 2 to 40 ms, release 25 to 250 ms, slow tail 1.5 to 6 s) are plausible values for this type of cell, not measured values.
3. **Cell law.** The cell values (700 ohm minimum, 5 Mohm dark, exponent 1.6) are chosen to give about 40 dB of maximum reduction, not taken from a datasheet.
4. **Detector threshold** is fixed at -20 dB, so the Input knob sets how hard the compressor works. Output is set by hand and has no automatic makeup gain.
5. **Stereo link** uses the louder of the two channels. The original stereo adjustment circuit is not modelled.
6. **Colour** is a generic tube-style soft saturation and does not model the transformers' frequency response.

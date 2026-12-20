# uF76

A VST3 (and standalone) optical compressor. The compression element is modelled on a vintage tube optical leveling amplifier (photocell shunt, two-stage light dynamics, soft-knee sidechain), driven by a fast limiter-style control set: Input, Output, Attack, Release, Ratio and a switchable meter.

## Presets
The bar at the top of the window lists the factory presets and **Your presets**. **<** and **>** step through them. **Save** asks for
a name and stores all the current settings in `Documents / uFx Presets / uF76` (a small `.ufxpreset` file, safe to copy to another
computer); **Delete** moves one of your presets to the trash, and **Open the presets folder** shows them. The same presets appear in
the uF76 built into The Workshop.

## Build

Requires CMake 3.22+ and a C++17 compiler. JUCE 8 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The VST3 lands in `build/uF76_artefacts/Release/VST3/`. The GitHub Actions workflow builds for Windows, macOS and Linux, and also builds a Windows installer (`uF76-Setup.exe`, in the `uF76-installer` artifact). The installer is unsigned, so Windows SmartScreen may warn when you run it.

## Layout

```
Source/dsp/OpticalComp.h   JUCE-free compressor model (cell, dynamics, detector, colour)
Source/PluginProcessor.*   parameters, 2x oversampling, presets, meters, mono/stereo handling
Source/PluginEditor.*      resizable GUI with a segmented meter
tests/DspTest.cpp          standalone DSP tests
docs/circuit-notes.md      schematic-to-DSP mapping and assumptions
```

## Controls

- **Input** (-12 to +24 dB): drives the sidechain, so more input means more compression.
- **Output** (-24 to +24 dB): makeup gain.
- **Attack / Release** (0 to 10, higher is faster): scale the cell timing. Release has a fast stage plus a slow tail that depends on how long the signal was compressed.
- **Ratio**: 4:1, 8:1, 12:1 or 20:1.
- **Colour**: tube-style saturation, adds even harmonics.
- **Link**: when on, both channels use the louder channel's level, which keeps the stereo image stable.
- **Meter**: gain reduction, output peak, or off.
- **Presets** menu at the top right. Presets are starting points.

Supported layouts: mono in/mono out, stereo in/stereo out, and mono in/stereo out. The plugin window is resizable and keeps its proportions.

## Status

First draft. The DSP tests pass, but the plugin target has not been compiled in this environment, and the sound has not been compared with hardware. See `docs/circuit-notes.md` for the assumptions to check.

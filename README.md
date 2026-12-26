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

## Installing (Windows, Mac and Linux)

Every push builds all three on GitHub. Open the run under **Actions** and download from its artifacts:

- **uF76-Windows** (from *Build*): run `uF76-Setup.exe`. The VST3 goes to `C:\Program Files\Common Files\VST3\uFx Audio`, the app to
  `C:\Program Files\uFx Audio`, with a Desktop shortcut if you want one.
  A copy from before the uFx Audio folder is removed. The bare VST3 is in the download too.
- **uF76-Mac** (from *Build Mac*): open `uF76-Mac.pkg`, for Intel and Apple Silicon, macOS 11 or later. It installs the VST3, the Audio
  Unit (Logic, GarageBand), and the app in *Applications / uFx Audio* with a Desktop shortcut if you want one. It is not signed with an Apple developer account, so the first time macOS
  blocks it: open *System Settings > Privacy & Security* and click *Open Anyway*.
- **uF76-Linux** (from *Build*): unpack `uF76-Linux.tar.gz` and run `./install.sh`. The VST3 goes to `~/.vst3/uFx Audio`, the app to
  the applications menu, with a Desktop shortcut if you want one.
  `./install.sh --uninstall` removes it. Built on Ubuntu 24.04 (needs glibc 2.39 or later).

## Bookends

The strip along the bottom puts the two amplifiers of Umberto's hand-built pedal around the whole plugin: a MOSFET booster with a
fixed 5k resistor in front and a Fetzer Valve JFET stage behind, with a volume knob ahead of the JFET. It is off by default and then a plain wire, so songs
saved before it sound the same. **Volume** at 0 dB is as loud as without Bookends; higher is louder and warmer. Switched on, the
two stages add about one sample of delay (0.02 ms), which is not reported to the host. Factory presets leave the strip as it is.

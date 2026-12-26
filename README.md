# The Black and Blue

Both versions of a classic studio FET limiter in one compressor, by Umberfield Audio. VST3, Audio Unit and standalone. It was called
uF76, and its files and this repository still are, so sessions made with uF76 keep working.

- **The Black**: the later, low-noise circuit. Tight and clean.
- **The Blue**: the first circuit. Rounder and grittier, with more 2nd harmonic the harder it works.
- **Opto**: uF76's own optical circuit, unchanged. Sessions and presets from uF76 open on it by themselves.

## Controls

- **Input** (-12 to +24 dB): the threshold is fixed, so more input means more compression.
- **Output** (-24 to +24 dB): the level into the output amplifier.
- **Attack / Release** (0 to 10, higher is faster): on Black and Blue 800 to 20 microseconds and 1.1 s to 50 ms. Release is slower
  after a long passage than after a short peak.
- **Ratio**: 4, 8, 12 or 20 to 1. **All** pushes every button in at once (Black and Blue only).
- **Color**: how much the circuit distorts. On Black and Blue, 5 is the circuit as modelled.
- **Just the Color**: no compression, the sound only runs through the circuit.
- **Link**: both channels follow the louder one.
- **GR / Out / Off**: what the meter shows.

## Presets

The list has factory presets and your own. **Save** puts all settings in `Documents / Umberfield Presets / The Black and Blue` (small `.ufxpreset`
files, safe to copy to another computer); presets saved with uF76 are listed too. **Delete** moves one of yours to the trash.

## Build

Requires CMake 3.22+ and a C++17 compiler. JUCE 8 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

```
Source/dsp/FetComp.h       the black and blue circuits, and the switch between all three
Source/dsp/OpticalComp.h   the optical circuit
Source/PluginProcessor.*   parameters, presets, sessions
Source/PluginEditor.*      the window, drawn in code
tests/                     DSP tests, and PluginTest (sessions, presets, pictures of the panels)
docs/circuit-notes.md      what is modelled, what was measured, and what is a guess
```

The models have not been compared with real hardware. The plugin is an independent design, not affiliated with or endorsed by any
manufacturer. Lettering: see FONTS-LICENSE.txt.

## Installing (Windows, Mac and Linux)

Every push builds all three on GitHub. Open the run under **Actions** and download from its artifacts:

- **TheBlackAndBlue-Windows** (from *Build*): run `TheBlackAndBlue-Setup.exe`. The VST3 goes to `C:\Program Files\Common Files\VST3\Umberfield Audio`, the app to
  `C:\Program Files\Umberfield Audio`, with a Desktop shortcut if you want one.
  A copy from before the Umberfield Audio folder is removed. The bare VST3 is in the download too.
- **TheBlackAndBlue-Mac** (from *Build Mac*): open `uF76-Mac.pkg`, for Intel and Apple Silicon, macOS 11 or later. It installs the VST3, the Audio
  Unit (Logic, GarageBand), and the app in *Applications / Umberfield Audio* with a Desktop shortcut if you want one. It is not signed with an Apple developer account, so the first time macOS
  blocks it: open *System Settings > Privacy & Security* and click *Open Anyway*.
- **TheBlackAndBlue-Linux** (from *Build*): unpack `TheBlackAndBlue-Linux.tar.gz` and run `./install.sh`. The VST3 goes to `~/.vst3/Umberfield Audio`, the app to
  the applications menu, with a Desktop shortcut if you want one.
  `./install.sh --uninstall` removes it. Built on Ubuntu 24.04 (needs glibc 2.39 or later).

## Bookends

The strip along the bottom puts the two amplifiers of Umberto's hand-built pedal around the whole plugin: a MOSFET booster with a
fixed 5k resistor in front and a Fetzer Valve JFET stage behind, with a volume knob ahead of the JFET. It is off by default and then a plain wire, so songs
saved before it sound the same. **Volume** at 0 dB is as loud as without Bookends; higher is louder and warmer. Switched on, the
two stages add about one sample of delay (0.02 ms), which is not reported to the host. Factory presets leave the strip as it is.

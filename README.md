# Xsynth

Xsynth is the realtime, MIDI-controlled synthesizer written by Steve J. Brookes in 1999. This is its Windows x64 VST3 port, with the port and graphical interface by Phaos.

The instrument retains its original monophonic synthesis model and highest-note priority. The GUI improvements do not add synthesis features or change the original parameter ranges.

![Xsynth Windows VST3 interface in the default STEEL theme](assets/xsynth-steel.png)

## Historical context

Xsynth was written by Steve J. Brookes in 1999 as a realtime, MIDI-controlled software synthesizer for Linux. Version 1.0.2 survives in the historic Linux software archives, where its source and Linux Software Map entry are dated August 6, 1999.

The original program belonged to a very different software-audio environment from today. It ran as a standalone X11 application and used the Open Sound System (OSS) for audio and MIDI, rather than a modern plugin API or DAW-hosted workflow. A typical setup was a Linux PC with an OSS-supported sound card and an external MIDI controller.

Xsynth itself was deliberately small and direct: two oscillators with independent pitch, balance and oscillator sync; one LFO; two envelope generators; a low-pass filter; and portamento. It was monophonic, using highest-note priority.

The program later became the basis for Sean Bolton's Xsynth-DSSI. That project began as a DSSI adaptation of Xsynth and subsequently added features such as polyphony, band-limited oscillators, a more stable filter mode and velocity-sensitive envelopes. In that form, Xsynth's basic synthesis model continued into the emerging Linux software-instrument ecosystem of the 2000s.

This repository returns to Steve Brookes' original Xsynth rather than Xsynth-DSSI or my own recent adaptation, Xsynth2000. The synthesis code remains his work; Phaos' contribution is the Windows VST3 port and its graphical interface.

## Platform and installation

Windows x64 with a VST3-compatible host.

After building, copy the complete `Xsynth.vst3` bundle into:

```text
C:\Program Files\Common Files\VST3\
```

Rescan plugins in your host if necessary. Keep the bundle's directory structure intact.

## Controls and appearance

- Drag knobs vertically: up increases the value, down decreases it.
- Hold Shift for fine adjustment.
- Double-click a continuous knob to restore its default.
- Click a waveform knob to advance; right-click to go backward.
- Click a waveform readout to open its complete selection menu.
- Use the mouse wheel to increase/decrease values or traverse selector choices.
- Oscillator Pitch remains continuous.
- LOAD PATCH and SAVE PATCH use original Xsynth `.Xpatch` files.

Click the XSYNTH logo to open About. Website and email links are clickable. THEME cycles through STEEL, 98, INDUSTRIAL, MULTIMEDIA, 2000 and SAND; STEEL is the default.

Theme selection is a per-user preference, independent of patches and synth state. The editor supports resizing and retains its existing host-managed size recall.

## Building from source

Requires Windows x64, CMake 3.25 or newer, a compatible Visual Studio C++ toolchain, and the Steinberg VST3 SDK with its submodules.

Place the SDK at `external/vst3sdk`. The expected SDK revision is recorded in `SDK_REVISION.txt`.

The matching source release ZIP includes the required SDK sources. For a Git clone, see [SOURCE.md](SOURCE.md) for pinned dependency setup and the complete build/validation instructions.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The plugin bundle is produced at:

```text
build/VST3/Release/Xsynth.vst3
```

The original Linux source and its README are retained for historical reference.

## Plugin identity

- Product: Xsynth
- Vendor: Phaos
- Current Windows port version: 1.0.2.1

## Credits and licensing

Xsynth by Steve J. Brookes, 1999.

Windows VST3 port & GUI by Phaos, 2026.

The original notices are retained in `AUTHOR` and `COPYING`. The original code, port code and original replacement wordmark are distributed under GPL-2.0-or-later. Incorporated Steinberg VST3 SDK components retain their MIT license notices.

See `CREDITS.md` and `assets/FONT-SOURCE.md` for attribution and artwork provenance.

Phaos: https://phaos.neocities.org/

Contact: phaos2000@pm.me


<p align="center">
  <img src="https://raw.githubusercontent.com/Phaos2000/yo/main/phaos.png?v=2" alt="PHAOS">
</p>

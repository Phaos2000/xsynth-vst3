# Xsynth Windows VST3 implementation / GUI milestone

## Current deliverables

- `build/VST3/Release/Xsynth.vst3`: Windows x64 VST3 bundle.
- `build/Release/xsynth_preview.exe`: interactive editor preview.
- `artifacts/with-dither-{100,125,150,200}.png`: native renderer with selective
  Floyd–Steinberg diffusion using 12-color panel/header/button ramps and a
  20-color teal knob-body ramp. Flat readout interiors, borders, metallic rims,
  fasteners, labels, numerals, pointers and indicator dots stay crisp.
- `artifacts/without-dither-{100,125,150,200}.png`: identical controls, state,
  palette, lighting and typography, with diffusion and quantization disabled.
- `AUDIT.md`: pre-implementation source audit and intentional adaptations.
- `SDK_REVISION.txt`: exact official SDK revision used by this checkout.

The current GUI uses the original fixed XSYNTH bitmap wordmark generated from
geometric primitives by tools/GenerateTitle.py. It is rendered with integer
pixel replication in the existing 48-pixel header and at the top of About.
The actual port version remains 1.0.2.1 in non-antialiased Tahoma.

Clicking the logo opens the raised, beveled credits panel with four screws.
Website/email links and THEME keep the panel open; other clicks dismiss it.
Six palettes share the existing control geometry. Theme preference is stored
under HKCU/Software/Phaos/Xsynth/UI and is never added to synth or patch state.
See GUI-QOL.md for the current GUI pass and validation.

The 2026-10-17 approved build has name Xsynth, vendor Phaos, and metadata version
1.0.2.1. The runtime is statically linked. Corner resizing and logical-size
controller state are implemented independently of host DPI. Actual DAW behavior
still needs the user's test. This is a host-test candidate: the processor state
concurrency and continuous automation issues in OPTIMIZATION_AUDIT.md remain
open. They were not changed during this approved GUI/build pass.

The revised brief's selective dithering is the default in the functional plugin.
Comparison previews without dithering remain available. The finish includes
dark compact headers, steel knob rims, small panel fasteners, flat recessed
readouts and shallow beveled buttons. This is the implementation checkpoint;
the main GUI and raised credits panel have now been approved.

## Build and use

Run `./build.ps1` from this folder with PowerShell 7, CMake 3.25+ and Visual Studio
2026's x64 C++/Windows SDK toolchain. This script normalizes duplicate environment
variable casing before invoking MSBuild, then builds and runs CTest.

The SDK is checked out in `external/vst3sdk` with its submodules. If absent,
clone https://github.com/steinbergmedia/vst3sdk recursively into that location,
then check out the revision in SDK_REVISION.txt and update submodules recursively.
The DSP tests can also build independently with `-DXSYNTH_PLUGIN=OFF`.
Run `./verify-gui.ps1` to regenerate both visual variants at four scales and
check deterministic texture, unchanged foreground pixels, flat readouts and
the logo/version baseline. Run `./package.ps1` after validation to create
`dist/Xsynth-1.0.2-win64-candidate.zip`, including the VST3 bundle, original
patches, source (SDK fetched separately), notices, previews and validation logs.

Copy the entire `.vst3` bundle into a host-scanned VST3 folder to try the plugin.
No installation into system plugin directories was performed by this task.
The bundle requires the Microsoft Visual C++ x64 runtime.

Drag a knob vertically; Shift gives fine adjustments. Mouse wheel adjusts values;
double-click resets. Waveforms have six discrete states. Load/save use native
file dialogs and original `.Xpatch` data. Power gates output rather than closing
the host. Host automation uses stable IDs documented in AUDIT.md. The plugin
implements host-driven content scaling; materials regenerate at the requested
resolution rather than stretching a screenshot.

To regenerate a comparison image using the same renderer as the plugin:

```powershell
./build/Release/xsynth_preview.exe --snapshot "C:\absolute\with.png" 100
./build/Release/xsynth_preview.exe --snapshot "C:\absolute\without.png" 100 --no-dither
```

## Verification performed

- Release x64 build succeeds with MSVC.
- Official Steinberg validator: **47 passed, 0 failed** (32/64-bit sample formats,
  automation, bus arrangements, varying buffers and sample rates, lifecycle).
- Core tests: parameter taper round trips; all **11** bundled original patches
  import/export; malformed patch rejection without partially applying state;
  state serialization; finite bounded audio at 44.1, 48, 96 and 192 kHz;
  deterministic audio; highest-note priority/fallback; release to silence.
- Built-plugin integration: binary loads through VST3 public interfaces;
  processor and controller state recall; editor construction; sample-offset MIDI;
  sample-offset power automation; identical output at block sizes 17 and 512;
  matching left/right output; three native editor attach/detach cycles, host
  content scaling at 100/125/150/200%, and balanced host edit gestures from
  actual native knob input. Window classes are unregistered when the last
  editor closes, and window-creation failure is reported to the host.
- Differential DSP: original `synth.c` equations are compiled into a portable
  harness, together with untouched `oscillator.c`, `volume.c` and `pitch_init.c`.
  Only Linux I/O, startup initialization and output capture are adapted. All
  11 patches pass a 32,768-sample held-MIDI-note-60 comparison at 44.1 kHz before
  int16 conversion, applying the same output clipping to both paths. Largest
  relative RMS difference observed is 0.00948%; five patches are sample-identical.
  This checks the original DSP directly without duplicating the port equations.
- Renderer inspected at 100% and 200%, with screenshots also exported at 125%
  and 150%. Repeat renders are byte-identical. Foreground pixel masks are
  unchanged by the dither comparison, and flat readouts contain only the
  background and solid text colors. Logo/version bottom pixels match exactly
  at all four scales. Title stays at the top with the version in normal Tahoma.

Logs are in `artifacts/build.log`, `artifacts/legacy-dsp.log` and
`artifacts/gui-verification.log` (also packaged under Validation). This is a
working port candidate: DAW-specific project recall, editor interaction/DPI
across hosts, long-duration stress tests and listening comparisons against a
running Linux original remain to be performed. The automated differential test
covers held notes at nominal sample rate, not every possible performance.
No universal sample-identical claim is made. The original's undefined startup
state is explicitly initialized for the comparison. Sample-rate corrections
and output clipping are documented in AUDIT.md.

## Source and licenses

Original GPL-2.0-or-later sources remain untouched; see COPYING and AUTHOR.
New port/test code and the original replacement wordmark are GPL-2.0-or-later.
See assets/FONT-SOURCE.md for the geometric artwork's provenance. The SDK carries
its own MIT license at external/vst3sdk/LICENSE.txt. Retain both notices.
The former external title charsets/reference screenshot are retired to ignored
internal artifacts and are not active source resources or distribution inputs.

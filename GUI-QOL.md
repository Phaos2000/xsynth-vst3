# Xsynth GUI / interaction pass

Historical validation record for the GUI-only pass preceding this standalone
release. Repository/release preparation is documented in SOURCE.md and CHANGELOG.md.

Completed locally on 2026-10-18. Product Xsynth, Windows port version 1.0.2.1.
This pass does not create a repository, select a public release version, package
binaries, create tags, install a plugin or publish anything.

## Authorship

Xsynth by Steve J. Brookes, 1999.

Windows VST3 port & GUI by Phaos.

The About panel uses this distinction, retains both copyright notices and states
GNU GPL v2 or later. Its website and email are fixed HTTPS/mailto links.
README.md contains the requested historical context and a current STEEL screenshot
immediately after the introduction. The original Linux README is retained.

## Preserved audio, parameters and identity

port/Core.h, port/Plugin.cpp and port/Version.h remain byte-identical to the
pre-change snapshot. Processor/controller code, class IDs, audio processing,
parameter IDs/count, normalized laws, MIDI response, mono/highest-note behavior,
patch codecs, state formats and version metadata were not changed.
port/Resources.rc changed only by removal of the obsolete embedded DNS image.
No synthesis feature or parameter was added.

The pre-change Release DLL was built before UI edits. It passed the original
four suites and SDK validator (51 tests, zero failures). The final candidate
passes all six configured suites: core, legacy_dsp, editor, plugin, gui_qol,
audio_parity. The final SDK validator also passes 51 tests with zero failures.

Paired pre/post DLL comparison: **972 renders, 15,925,248 stereo samples,
zero differing samples**, comparing float and double buffers byte-for-byte.
Coverage includes 18 states (defaults, all 11 bundled original patches and six
targeted oscillator/envelope/filter/modulation states), three sample rates
(44.1/48/96 kHz), three block sizes (17/128/512), and three pitch sequences.
Sequences cover note priority/fallback, note-off, glide, sync, sample-offset
pitch bend/CC1/filter automation, power and transport stop. This is parity
between the pre/post Windows port, not a bit-identical claim about the original
Linux program's undefined startup or platform output conversion.

Native .Xpatch GUI Save/Load tests retain the exact 209-byte codec output.
Processor state bytes and parameter identities are also checked through VST3.
No audio baselines or original patch files were regenerated.

## GUI and interaction

- The existing 500 x 525 panel layout plus 48-pixel header, knob geometry and
  faithful control set are retained.
- STEEL is default; 98, INDUSTRIAL, MULTIMEDIA, 2000 and SAND use the same
  procedural renderer, authored palettes and selective Floyd-Steinberg dithering.
  Main panels, About, fields, labels, buttons, unlit switches, pointers, borders,
  screws and bitmap title are covered. Main/About contact sheets were visually
  inspected, including text and link contrast on light and dark themes.
- All continuous knobs drag vertically, up increases/down decreases, Shift is
  tenfold fine adjustment, and double-click restores the existing default.
  Continuous wheel increments are 0.01 normalized, or 0.001 with Shift.
  Pitch remains continuous; arbitrary host values are not semitone-quantized.
- Waveform knob clicks cycle forward; right-click cycles backward. The existing
  waveform readouts now open native menus on completed clicks, not mouse-down.
  Canonical order remains SIN, TRI, SAW+, SAW-, SQR, PUL. Menu, wheel, display
  and click mapping share Selectors.h. Wheel endpoints clamp; cycling wraps.
  Sync, slope and Power buttons support forward/reverse cycling and wheel.
- Popup/file-dialog scopes block and drain dismissal-tail input; a held
  dismissal captures only its matching release. There are no module context
  menus to add or override. Background right-click does not edit a parameter.
- The raised, screwed About panel uses a clean title at the top. Other clicks
  dismiss it, while website/email and THEME remain active. Rapid native
  double-click sequences and dismissal over underlying knobs are tested.

The GUI suite passes **576 continuous-knob cases and 576 selector starting-value
cases** across six themes and 100/125/150/200% scales. Every shape/menu choice,
both wheel directions, clamping/wrapping, popup checkmarks/cancellation,
menu/wheel agreement, click-through guards, balanced automation gestures, About
links and preference behavior are exercised.

Theme preference: HKCU\Software\Phaos\Xsynth\UI, DWORD Theme (0-5), STEEL fallback.
It is separate from patches, processor state and controller state, and uses its
own product key. Tests use a temporary test-only key and remove it afterward;
snapshot previews neither load nor save user preferences.

Existing corner resizing, aspect ratio and DPI behavior remain in unchanged
port/Plugin.cpp. Host-managed XSUI v1 retains the same 16-byte width state.
Tests cover 750 x 860 size recall and subsequent 2x scaling to 1500 x 1719.
No new per-user resize storage or patch field was introduced.

## Artwork and licensing

The current XSYNTH title uses the project's clean, original geometric wordmark
construction. tools/GenerateTitle.py defines only six letter masks, with no
external charset/image input. Native canvas: 189 x 38. Generation and compiled
pixel data were checked exactly; header and About use integer replication and
a one-native-pixel hard shadow, with no antialiasing or filtering.

CRYPGRAU, DNS, the former reference screenshot and old charset mockup script
were retired from active assets/tests to ignored internal audit history.
The final binary was checked directly: old RCDATA resource 101 is absent.
Current assets contain the original wordmark PNG/provenance and new screenshot.
No unresolved artwork is used by the current source or built GUI.

COPYING and AUTHOR are preserved. The original source and port retain
GPL-2.0-or-later notices. The original wordmark/generator are GPL-2.0-or-later;
this does not claim Phaos authored Steve Brookes' synthesizer or claim exclusive
copyright in AI-assisted output. VST3-SDK-LICENSE.txt preserves the SDK MIT notice.
No other unresolved GUI/artwork redistribution blocker was found in this audit.

The legacy workspace candidate packager was disabled and is omitted from this
standalone source. It referenced historical builds/previews containing retired
artwork. Release staging uses the current clean source and validated candidate,
with the required notices and SDK dependency documentation.

## Changed files

- UI: port/Editor.cpp, port/Editor.h, port/Preview.cpp, port/Resources.rc;
  new port/Theme.h, port/ThemePreference.h, port/Selectors.h; replaced
  port/TitleBitmap.h and assets/xsynth-title-native.png.
- Artwork/tooling: new tools/GenerateTitle.py; tests/rebuild-title.ps1 now wraps
  the original generator; assets/FONT-SOURCE.md updated; assets/xsynth-steel.png
  added; retired assets/CRYPGRAU.png, assets/dns-space.png,
  assets/approved-reference.png and tests/mockup-metal-title.ps1 from active source.
- Tests/build: CMakeLists.txt, tests/EditorTests.cpp, tests/PluginTests.cpp;
  new tests/AudioParityTests.cpp, tests/GuiQolTests.cpp, tests/UiFixtures.h.
- Documentation/notices: README.md, CREDITS.md, IMPLEMENTATION.md, PRODUCTS.md,
  GUI-QOL.md, VST3-SDK-LICENSE.txt; .gitignore excludes internal/other-project
  trees and caches. The historical package.ps1 workflow is omitted here.

Logs, pre-change source/build, current build, contact sheets and hash manifests
are under artifacts/faithful-gui-qol/ and are not release packages.

The source is ready for a separately authorized clean standalone-repository
staging pass. Xsynth 2000's source and GitHub checkout were checked unchanged.
No repository creation, push, tag, public-version choice, package or release
publication was performed. Actual host listening/project-recall remains a user
check before a public binary release.

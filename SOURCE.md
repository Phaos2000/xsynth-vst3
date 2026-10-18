# Building Xsynth

Xsynth by Steve J. Brookes, 1999. Windows VST3 port & GUI by Phaos.

This repository contains the Windows port, original Linux source/notices,
original patches, clean GUI artwork/generator and relevant regression tests.
The source release archive contains these same committed files and the required
MIT-licensed Steinberg SDK source subset used to build the binary. The subset
omits unused VSTGUI, tutorials, documentation and plugin-example assets.

## Windows x64 Release build

Install CMake 3.25+ and Visual Studio with the Desktop development with C++
workload and Windows SDK. This release was built with Visual Studio 18 2026.

The matching source release ZIP already includes the required SDK sources at
external/vst3sdk. When cloning the Git repository or using GitHub's automatic
source archive instead, obtain the pinned dependency separately:

```powershell
git clone https://github.com/steinbergmedia/vst3sdk.git external/vst3sdk
git -C external/vst3sdk checkout 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
git -C external/vst3sdk submodule update --init --recursive
```

The SDK is a separate dependency; its repository/history is not part of this
project's Git history. SDK_REVISION.txt records the root revision. The release
source archive also includes SDK-COMPONENTS.txt with component revisions.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Output: build/VST3/Release/Xsynth.vst3. The SDK validator runs after linking.
The source-only build registers five suites. The release validation additionally
ran audio_parity with the private frozen pre-GUI-change DLL, for six suites:

```powershell
cmake -S . -B build -DXSYNTH_PARITY_REFERENCE="C:/path/to/frozen/Xsynth.vst3"
ctest --test-dir build -C Release --output-on-failure
```

That historical binary is not included. Do not regenerate it to hide an audio
difference. Release validation compared 972 paired renders and 15,925,248 stereo
samples with zero differing samples. See GUI-QOL.md for scope and limitations.

## GUI assets and notices

The generated title header and native PNG are checked in; Python is not needed
to compile the plugin. Regenerating the original fixed wordmark requires
Python 3 and Pillow: python tools/GenerateTitle.py. No external font is used.

Keep COPYING, AUTHOR, CREDITS.md and VST3-SDK-LICENSE.txt with redistributed
source/binaries. Each SDK component retains its MIT notices. The original
Linux README and source files retain Steve Brookes' attribution and GPL notices.

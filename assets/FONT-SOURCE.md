# Original fixed XSYNTH wordmark

The current title is original bitmap artwork constructed from geometric
primitives for the Phaos project. The six XSYNTH glyphs use the project's clean
polygon construction, shortened to a 189 x 38 native grid. No external font
pixels, contours, charset masks or image files are inputs to the generator.

Source: tools/GenerateTitle.py. Outputs: port/TitleBitmap.h and
assets/xsynth-title-native.png. These contain only the fixed XSYNTH wordmark,
not a general-purpose font. Code and newly constructed artwork are provided
under GPL-2.0-or-later; see COPYING. This does not claim authorship of the
original Xsynth synthesizer or exclusive copyright in AI-assisted output.

The main header and About panel share the same resource. Native pixel-center
polygon coverage has no antialiasing. Rendering uses integer pixel replication
and the six procedural theme palettes, with no filtered resampling.

The former CRYPGRAU-derived title, DNS resource and old reference screenshot
have been removed from active assets and source resources. Their unresolved
redistribution provenance is not asserted to be resolved by GPL licensing.
Historical copies exist only under ignored internal artifacts/checkpoints/builds;
they must not be included in a future repository or distribution.

Regenerate with Python 3 and Pillow: python tools/GenerateTitle.py.

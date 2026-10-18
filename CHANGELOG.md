# Xsynth 1.0.2.1

First standalone Windows x64 VST3 release of Xsynth, Steve J. Brookes' 1999
synthesizer. Windows VST3 port & GUI by Phaos.

- Original monophonic/highest-note synthesis, faithful parameters and .Xpatch
  compatibility retained.
- Six GUI themes, with STEEL as default and a separate per-user preference.
- Crisp original XSYNTH wordmark, About/contact links, complete waveform
  menus and consistent wheel/click/reverse/fine/reset interactions.
- Resizable editor with existing host-managed size recall and DPI support.

The GUI pass changed no DSP/processor source, parameter IDs, state formats,
original patches or version metadata. Pre/post Windows DLL audio comparisons
were sample-identical. See GUI-QOL.md, AUDIT.md and OPTIMIZATION_AUDIT.md for
validation scope and known limitations; actual DAW listening/project recall
remains a user check.

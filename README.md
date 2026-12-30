# ViPER4EQ-APO: ViPER effects as a VST2 for Equalizer APO

A personal wrapper that runs [ViPERDSP](https://github.com/likelikeslike/ViPERDSP) inside Equalizer APO (64-bit). Loads and saves ViPER4Android-style presets. Written with Claude (AI).
(i got zero experience with coding)

## Build (Linux or WSL, with mingw-w64)
1. Clone ViPERDSP next to this folder, then `git -C ../ViPERDSP checkout 37efd717b34e45889de118d3948750fc79619fba`
2. `bash build.sh`
3. Copy `ViPERFull.dll` into `EqualizerAPO\VSTPlugins`

Keep the `-include stdlib.h` flag: without it the compressor silently stops working.

## Credits and licensing
- DSP: ViPERDSP (reverse-engineered; its README says personal, non-commercial use only). It is not included here, and no binaries are published.
- Preset format and conversions follow [ViPER4Android](https://github.com/likelikeslike/ViPER4Android) (GPL-3.0).
- json.hpp: nlohmann/json (MIT).

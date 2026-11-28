# Notices and attribution

This is a from-scratch, behavioural re-implementation of *Ratchet & Clank:
Clone Home*, the unreleased *Ratchet and Clank 2* J2ME prototype (240x320),
written by reading the game's own decompiled bytecode. The decompilation, the C++
translation of the game classes and the portable engine come from
[samioan/rac-j2me-remastered](https://github.com/samioan/rac-j2me-remastered)
(`clonehome/`), and are used here with the same terms. This project is not
affiliated with, endorsed by, or supported by Sony Interactive Entertainment,
Sony Pictures, Insomniac Games, or the game's original developers and
publishers.

## What this project does not contain

**The game.** No original `RAC-*.jar`/`.jad`, and no resource bank (`RP1`,
`RP2`, `RP3`) or any image, level or sound data taken from it, is committed here
or distributed with any release — see `.gitignore`. The Java-derived C++ under
`src/gen/` is the record of the reverse engineering and the released executable
contains code derived from it; neither can run without the original data, which
you supply yourself.

## This fork's own work

- `src_vita/` — the PS Vita platform layer (vita2d/GXM presentation, SceCtrl
  input bindings, SDL2_mixer audio, memory-card storage, the Settings rows).
- `CMakeLists.txt`, `build_vita.sh`, `make_vita_sce_sys.py` — the VitaSDK build
  and packaging; the LiveArea art is generated from the project's own banner.
- Release VPKs contain only `eboot.bin`, `param.sfo` and the LiveArea art.

## Third-party code

| Component | Licence | Where |
|---|---|---|
| `stb_image` | public domain / MIT | `third_party/stb/` |
| `puff` (zlib's reference inflate) | zlib | `third_party/puff/` |
| VitaSDK, vita2d, SDL2, SDL2_mixer | as their projects state | linked, not vendored |

## Trademarks

"Ratchet & Clank" and "Ratchet & Clank: Clone Home" are trademarks of Sony
Interactive Entertainment LLC. All names are used here for identification and
documentation of the decompilation process only.

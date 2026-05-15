# AmiTeletext Amiga Application Notes

This repository now includes a first AmigaOS GUI prototype in `src/` plus a cross-build `Makefile`.

Current implementation choices:

- GUI stack: Intuition + GadTools on a custom 640x320 screen.
- Runtime target: safe AmigaOS 3.1 baseline without requiring ReAction or MUI.
- CPU baseline: Motorola 68020 minimum, matching an Amiga 1200 target.
- Network layer: plain `bsdsocket.library` HTTP support is implemented, but the public API is HTTPS-only, so a real live client still needs either AmiSSL integration or a TLS-terminating HTTP gateway.
- Fixtures: `channels_live.json` stays at the repo root, and EP1 page fixtures now live under `pages/` such as `pages/page100_live.json` and `pages/welcome_100.json`.
- Rendering: EP1 control codes for colour, graphics mode, conceal, hold/release and background switching are handled. Three-digit page references are exposed as clickable hit targets.

Why not ReAction?

ReAction headers are present in the SDK, but it is not a dependable AmigaOS 3.1 runtime baseline. For a clean 3.1+ application, GadTools/BOOPSI is the safer default. If you later decide to target 3.5/3.9 explicitly, ReAction becomes a stronger option for chooser-style controls.

Build with the installed cross-compiler:

```sh
make
```

The default GCC build now targets `-m68020`, and the default vbcc build targets `-cpu=68020`.

Known next step:

- Add AmiSSL-backed HTTPS transport while keeping `bsdsocket.library` as the underlying socket provider.
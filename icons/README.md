# AmiTeletext Icon Assets

This directory contains derived icon assets generated from the high-resolution source image at `AmiTeletext-icon.png`.

These PNG files are source assets only. They are not native Amiga Workbench icon files.

Files:

- `AmiTeletext-icon-workbench-46.png`: normal-state Workbench-sized icon source
- `AmiTeletext-icon-workbench-selected-46.png`: selected-state Workbench-sized icon source
- `AmiTeletext-icon-workbench-46-16color.png`: indexed 16-color version for classic Amiga/NewIcons import workflows
- `AmiTeletext-icon-workbench-selected-46-16color.png`: indexed 16-color selected-state version
- `AmiTeletext-icon-workbench-46-16color.iff`: normal-state 4-plane ILBM/IFF for Amiga-side import
- `AmiTeletext-icon-workbench-selected-46-16color.iff`: selected-state 4-plane ILBM/IFF for Amiga-side import

Why PNG and not `.info`?

The actual Workbench icons live in `AmiTeletext.info` and `Install.info`, and a NewIcons-style icon also ends up embedded inside those `.info` files. This Linux workspace can prepare clean import sources, but the final Amiga `.info` files should be assembled on AmigaOS with an icon editor or NewIcons-aware tool.

AmigaOS 3.1 baseline note:

- Do not assume a stock AmigaOS 3.1 system can read PNG files directly.
- The PNG files in this directory are meant to be imported or converted by an icon editor or helper tool.
- The final deliverables are still `AmiTeletext.info` for the application and `Install.info` for the Installer project icon.
- The `.iff` files in this directory are standard ILBM images and are the most Amiga-friendly import sources produced in this repository.

Recommended replacement workflow on AmigaOS:

1. Keep a backup of the current `AmiTeletext.info`.
2. If you need to recreate the icon files or reapply tooltypes, run `Execute MakeIcons.sh` first.
3. Open `AmiTeletext.info` in your preferred icon editor.
4. Prefer importing `AmiTeletext-icon-workbench-46-16color.iff` as the normal image.
5. Prefer importing `AmiTeletext-icon-workbench-selected-46-16color.iff` as the selected image.
6. If your tool does not like those ILBM files, try the `*-16color.png` versions or the plain PNG files instead.
7. Save the result back as `AmiTeletext.info`.
8. Verify that the icon still contains these tooltypes:
   - `STACK=65536`
   - `CHANNEL=rtsun`
   - `PAGE=100`
9. Verify that `Install.info` still contains `APPNAME=AmiTeletext` and `SCRIPT=Install`, and that its default tool is set to `Installer`.

Important:

- `MakeIcons.sh` creates generic `AmiTeletext.info` and `Install.info` icons. Run it before importing custom artwork, not after.
- If your icon editor discards tooltypes, add them back manually or rerun the `AddToolTypes` lines from `MakeIcons.sh`.
- For a NewIcons-style icon, use the same 46x46 ILBM or PNG artwork as the import source inside a NewIcons-aware icon editor and then save the resulting `.info`.
- If your Amiga icon tool cannot import PNG directly, convert or redraw the artwork in a format that tool accepts and then save the finished `.info`.

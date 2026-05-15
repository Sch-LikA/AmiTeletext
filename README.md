# AmiTeletext

AmiTeletext is a native AmigaOS 3.x teletext browser that loads Swiss teletext pages from the public `api.teletext.ch` service and renders them in an Intuition/GadTools GUI.

The current codebase targets an Amiga 1200 style baseline:

- AmigaOS 3.1 compatible GUI stack using Intuition and GadTools
- Motorola 68020 minimum CPU target
- HTTPS transport via AmiSSL on top of `bsdsocket.library`
- EP1 teletext decoding with local JSON fixtures for offline fallback and development
- public-screen friendly window sizing for PAL and NTSC class displays

## Current Status

Implemented today:

- native GUI application in `src/`
- live channel and page loading from `https://api.teletext.ch`
- local fallback fixtures in `channels_live.json` and `pages/`
- clickable page links inside the teletext display
- bookmarks and a configurable home page stored in `ENV:` and `ENVARC:`
- text and ILBM export from the GUI
- locale support with English built-ins and catalog sources for French, German and Italian

Important limitation:

- the public API is HTTPS-only, so a real live Amiga build needs AmiSSL correctly installed and enough stack available at runtime

## Software Requirements

### Runtime Requirements On Amiga

- AmigaOS 3.1 or newer
- 68020 or better
- `bsdsocket.library` version 4 or newer
- AmiSSL v5 for live HTTPS access
- at least 64 KB stack for runtime, with 128 KB configured by the program itself
- the runtime data files next to the executable:
  - `channels_live.json`
  - `pages/` with the welcome fixtures

### Required Amiga Libraries

Required for the application itself:

- `intuition.library` version 37+
- `graphics.library` version 37+
- `diskfont.library` version 37+
- `locale.library` version 37+
- `gadtools.library` version 37+ for menus and parts of the GUI
- `gadgets/chooser.gadget` for the channel and rubric selectors
- `gadgets/string.gadget` for the page input field

For AmigaOS 3.1 and similar pre-ReAction systems, the chooser and string gadgets are typically provided by ClassAct. In practice, AmiTeletext requires a ClassAct installation on those systems. A ClassAct 2.0 demo is available on Aminet.

Required for live networking:

- `bsdsocket.library` version 4+
- `amisslmaster.library` from AmiSSL v5
- the AmiSSL v5 runtime opened through `OpenAmiSSLTags()`

Optional but recommended:

- `asl.library` version 37+ for file requesters used by `Open...`, `Export Text...` and `Export ILBM...`

If `asl.library` is missing, the application still starts, but requester-based features are unavailable.

Licensing note:

- AmiTeletext itself is licensed under Apache-2.0.
- AmigaOS libraries, AmiSSL, ClassAct, and other third-party runtime components remain separate dependencies under their own licenses.
- This repository does not treat those external libraries as relicensed project code.

### Hardware Requirements

Minimum practical target:

- Amiga 1200 class machine or compatible emulator
- Motorola 68020 CPU or better
- enough RAM for AmigaOS, AmiSSL and the GUI application to run comfortably
- a display mode that can show the application's resized window on PAL or NTSC public screens
- TCP/IP stack providing `bsdsocket.library` if live API access is needed

Recommended for live HTTPS use:

- 68020+ system with a stable TCP/IP stack and AmiSSL installation
- at least 128 KB stack available for the program, especially when started from Workbench
- emulator or real hardware with enough free memory to avoid TLS and GUI startup failures under AmiSSL

## Running The Application

The repository includes a standard Commodore Installer script called `Install`.
On an Amiga system with Installer available, start that script from Workbench
using `Install.info` or by running `Installer Install` from the Shell to copy
the program files, fixtures and locale catalogs to their expected destinations.
See `INSTALLER.md` for a short Installer 43.3 usage reference and examples.

Copy the following to your Amiga system or emulated Amiga environment:

- `AmiTeletext`
- `channels_live.json`
- the `pages/` directory
- optionally the generated locale catalogs under `locale/build/`

At startup, AmiTeletext loads its initial page in this order:

1. saved home page from `ENVARC:AmiTeletext/homepage.prefs`
2. language-specific welcome fixture such as `pages/welcome_fr_100.json`
3. generic `pages/welcome_100.json`
4. live page 100 from the first available channel
5. built-in emergency page

If launched from Workbench, the program opens its own console for diagnostics. If live HTTPS access fails, the local welcome fixtures still allow the GUI to start.

Why GadTools and not ReAction?

ReAction headers may be available in some SDK setups, but ReAction is not a dependable AmigaOS 3.1 runtime baseline. AmiTeletext therefore stays on Intuition, GadTools and BOOPSI-level components that fit a cleaner 3.1 target.

## Basic Manual

### Main GUI Workflow

When the application opens, it shows a teletext page plus controls for channel and page navigation.

Basic use:

- choose a channel from the channel selector
- choose a rubric if available
- enter or adjust a three-digit page number
- click page references inside the teletext display to follow links
- use the previous and next controls for sequential page browsing

Keyboard and menu behavior:

- `Ctrl+O`: open a local page JSON file
- cursor left: previous page
- cursor right: next page
- `File -> Export Text...`: export the current page as plain text
- `File -> Export ILBM...`: export the current page as an ILBM image
- `Help -> About...`: show version and project information

### Bookmarks And Home Page

The `Bookmarks` menu supports:

- `Add Bookmark`
- `Set as Home Page`
- `Clear All Bookmarks`
- direct loading of saved bookmark slots

Bookmarks are stored in both:

- `ENV:AmiTeletext/bookmarks.prefs`
- `ENVARC:AmiTeletext/bookmarks.prefs`

The saved home page is stored in:

- `ENVARC:AmiTeletext/homepage.prefs`

### Local Fixtures And Offline Use

The application expects these development/runtime fixtures:

- `channels_live.json` in `PROGDIR:`
- page fixtures in `PROGDIR:pages`

This allows AmiTeletext to show welcome and sample pages even when live networking is unavailable.

## Helper Scripts

The repository also includes host-side scripts for inspecting live API output.

`decode_ep1.sh`:

```sh
./decode_ep1.sh <channel> <page> [subpage_index]
```

Example:

```sh
./decode_ep1.sh srf1 100 0
```

This script:

- fetches a live page JSON response
- decodes the EP1 header, content and command row
- concatenates them into a full 25-row EP1 dump
- prints row-by-row hex and ASCII previews

`render_ep1_ansi.sh`:

```sh
./render_ep1_ansi.sh [--raw] [--ascii-mosaic] [--cycle] [--delay SECONDS] <channel> <page> [subpage_index]
```

Examples:

```sh
./render_ep1_ansi.sh srf1 100
./render_ep1_ansi.sh --cycle --delay 2 srf1 100
./render_ep1_ansi.sh --raw srf1 100 0
```

This script renders live EP1 data in a terminal using ANSI colors, with optional raw dumps and subpage cycling.

## Repository Layout

- `src/`: main Amiga application sources
- `pages/`: welcome fixtures and captured sample pages
- `locale/`: catalog description and translation sources
- `scripts/`: helper generators such as the welcome-page generator
- `examples/`: standalone networking and HTTPS experiments
- `icons/`: source artwork and import-sized assets for building the final `AmiTeletext.info` icon on AmigaOS
- `API_DOCUMENTATION.md`: notes on the observed teletext API behavior
- `README_AMIGA_APP.md`: compatibility note pointing to this README

## Development Notes

- the live `/channels` response currently returns mixed-case or uppercase channel names, while page requests should be built with lowercase channel identifiers
- locale catalogs are not built by default during `make`
- new project-owned source files should keep the same short Apache-2.0 header used in `src/`, `examples/`, and the helper scripts
- the top-level `README.md` is intended as the GitHub-facing overview; deeper implementation notes remain in the other documentation files

## Build System

The repository currently ships two build entry points.

### Build Host Requirements

For the main GCC-based build on Linux:

- GNU `make`
- Python 3 for welcome-page generation
- an Amiga cross-compiler at `/opt/amiga/bin/m68k-amigaos-gcc`, or an override via `AMIGA_GCC=...`
- Amiga NDK/include files reachable through the default include paths used in `Makefile`

For locale catalog generation:

- either a native runnable `CatComp` in `PATH` or passed as `CATCOMP=...`
- or `vamos` plus an Amiga `CatComp` binary for `make catalogs-vamos`

For the optional vbcc path:

- `vc`, `vbccm68k`, `vasm` and `vlink`
- a working vbcc configuration tree exposed through `VBCC_ROOT`

For the shell helper scripts:

- `curl`
- `jq`
- `perl`
- `base64`

### 1. Main Build: GCC Cross-Compiler

The default `Makefile` is the supported build path and compiles the full application, including locale support and bookmark handling.

Build the executable:

```sh
make
```

This produces the Amiga executable `AmiTeletext` in the repository root.

Useful targets:

- `make`: build the main application with `m68k-amigaos-gcc`
- `make clean`: remove the main executable and generated locale catalogs
- `make welcome-pages`: regenerate the bundled welcome fixtures
- `make catalogs` or `make catalogs-vamos`: build the locale catalogs used by the installer and release packaging
- `make release-stage`: assemble a distribution tree under `tmp/release-stage/` without writing an archive
- `make release-lha`: create an `.lha` release archive under `tmp/releases/` when a create-capable LHA tool is installed

The release packaging script expects the binary, page fixtures, application icon and locale catalogs to already exist. It auto-detects a create-capable archiver, preferring `jlha` when available. On Ubuntu/Mint systems where `/usr/bin/lha` is the extract-only `lhasa` variant, installing `jlha-utils` is the simplest way to enable `make release-lha`.

Common overrides:

```sh
make AMIGA_GCC=/path/to/m68k-amigaos-gcc
make PYTHON=/usr/bin/python3 welcome-pages
make CATCOMP=/path/to/CatComp catalogs
make VAMOS=/path/to/vamos catalogs-vamos
```

### 2. Optional Build: vbcc

`Makefile.vbcc` is present for environments that prefer vbcc, but it is currently more limited and guarded by preflight checks.

What it does today:

- verifies that `vc` exists
- checks that vbcc is configured correctly
- checks that `vlink` is available before full linking
- supports an object-only compile test via `make -f Makefile.vbcc test`

What to expect:

- if vbcc is not fully configured, the makefile fails early with an explicit diagnostic
- the GCC makefile remains the primary documented path for normal builds

Examples:

```sh
make -f Makefile.vbcc test
make -f Makefile.vbcc \
  VC=/opt/amiga/bin/vc \
  VBCC_ROOT=/opt/amiga/vbcc \
  TOOL_BIN=/opt/amiga/bin
```

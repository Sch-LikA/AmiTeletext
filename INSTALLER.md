# AmiTeletext Installer 43.3 Notes

This repository ships a Commodore Installer script named `Install`.
The script is written to stay within common Installer 43.3-era features rather
than depending on newer extensions.

## How To Start It

Workbench:

- double-click `Install.info`
- make sure its default tool is `Installer`

Shell:

```sh
Installer Install
```

If Installer reports stack-related issues when started from Shell, raise the
Shell stack first:

```sh
Stack 10000
Installer Install
```

## What The Script Does

The AmiTeletext `Install` script performs these steps:

1. shows a `welcome` message
2. asks for a destination drawer with `askdir`
3. creates `AmiTeletext` under that drawer with `makedir`
4. copies the main program files with `copyfiles`
5. copies the `pages/` fixture directory with `copyfiles`
6. creates missing `LOCALE:Catalogs/...` drawers with `makedir`
7. installs the French, German and Italian catalogs with `copyfiles`
8. updates the installed AmiTeletext icon with `tooltype`
9. shows a final completion `message`

## Common Installer 43.3 Commands

These are the most useful commands for simple AmigaOS installers.

### `welcome`

Displays the initial installer text.

Example:

```lisp
(welcome
  "Welcome to the AmiTeletext installation utility."
)
```

### `askdir`

Prompts the user for a destination directory.

Example:

```lisp
(set #install-root
  (askdir
    (prompt "Choose an installation destination.")
    (help @askdir-help)
    (default "SYS:Utilities")
  )
)
```

### `makedir`

Creates a directory if it does not already exist.

Example:

```lisp
(if (not (exists #install-dest (noreq)))
  (
    (makedir #install-dest
      (prompt "Creating the program drawer...")
      (help @makedir-help)
    )
  )
)
```

### `copyfiles`

Copies files or a whole directory tree.

Copy selected files:

```lisp
(copyfiles
  (prompt "Copying program files...")
  (help @copyfiles-help)
  (source "")
  (dest #install-dest)
  (choices "AmiTeletext" "AmiTeletext.info" "channels_live.json")
)
```

Copy a whole directory:

```lisp
(copyfiles
  (prompt "Copying page fixtures...")
  (help @copyfiles-help)
  (source "pages")
  (dest (tackon #install-dest "pages"))
  (all)
)
```

### `tooltype`

Updates an icon after files have been copied.

Example:

```lisp
(tooltype
  (prompt "Updating AmiTeletext icon tooltypes...")
  (dest (tackon #install-dest "AmiTeletext"))
  (setstack 65536)
  (settooltype "CHANNEL" "rtsun")
  (settooltype "PAGE" "100")
)
```

This is the preferred Installer-side way to set icon metadata such as stack
size and tooltypes.

### `message`

Displays a final status message.

Example:

```lisp
(message
  "Installation complete."
)
```

## Useful Built-In Helpers

Installer provides some built-in variables and helper functions that are common
in older scripts:

- `@app-name`: application name shown by Installer
- `@askdir-help`, `@copyfiles-help`, `@makedir-help`: default help strings
- `tackon`: safely append a file or directory name to a path
- `exists`: test whether a file or directory is already present
- `cat`: concatenate strings for a final message

## Compatibility Notes For 43.3

For broad compatibility with Commodore Installer 43.3, keep scripts simple:

- prefer `askdir`, `makedir`, `copyfiles`, `tooltype`, and `message`
- avoid depending on newer or uncommon extensions when an older primitive works
- prefer explicit paths and explicit copy steps over clever abstractions
- update icon tooltypes after copying the target file into place
- test from both Workbench and Shell if the installer is meant to support both

## AmiTeletext-Specific Defaults

The current AmiTeletext installer writes these defaults into the installed icon:

- `STACK=65536`
- `CHANNEL=rtsun`
- `PAGE=100`

The installer also copies these locale catalogs:

- `LOCALE:Catalogs/francais/AmiTeletext.catalog`
- `LOCALE:Catalogs/deutsch/AmiTeletext.catalog`
- `LOCALE:Catalogs/italiano/AmiTeletext.catalog`

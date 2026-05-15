# AmiTeletext Debug Output

This debug-enabled build includes trace output to help identify where the application may be hanging.

## Output Sequence at Startup

When you run the application, you should see output in this order:

```
AmiTeletext: Starting up...
AmiTeletext: API context initialized.
api_load_channels: Loading channels...
api_load_channels: Reading fixture file: channels_live.json
api_load_channels: Read result = <bytes>
api_load_channels: Parsing JSON...
api_load_channels: Parse result = 0, channel_count = <N>
AmiTeletext: Loaded <N> channels.
AmiTeletext: Loading welcome page...
api_load_page: Loading page 100 for channel WELCOME
api_load_page: Trying fixture: ./pages/welcome_100.json
api_load_page: Read result = <bytes>
api_load_page: Parsing page JSON...
api_load_page: Parse result = 0
AmiTeletext: Page loaded: channel=WELCOME, page=100
AmiTeletext: Starting GUI...
gui_run: Initializing GUI context...
gui_run: Opening GUI...
GUI: Opening libraries...
GUI: IntuitionBase = <address>
GUI: GfxBase = <address>
GUI: GadToolsBase = <address>
GUI: DiskfontBase = <address>
GUI: AslBase = <address>
GUI: Screen opened successfully.
GUI: Font and palette initialized.
GUI: Visual info obtained.
GUI: Window opened successfully.
GUI: Initialization complete.
gui_run: GUI opened successfully. Refreshing display...
gui_run: Entering event loop.
```

## Interpreting Output

- **If output stops after "AmiTeletext: Starting up..."**
  → Issue with channel loading (fixture file not found?)

- **If output stops after "api_load_channels:"**
  → Issue reading or parsing channels.json

- **If output stops after "AmiTeletext: Page loaded:"**
  → Issue with GUI initialization

- **If output stops during "GUI: Opening libraries..."**
  → Specific library failed to open (check which one)

- **If output stops at "GUI: Screen opened successfully..."**
  → Issue with screen, palette, font, or visual info

- **If output stops at "GUI: Window opened successfully..."**
  → Window creation succeeded, but gadget/menu setup failed

- **If you see "gui_run: Entering event loop."**
  → GUI initialized correctly; issue may be with event handling or rendering

## Running on Real Amiga

To capture debug output on a real Amiga:

1. Redirect output to a file:
   ```
   AmiTeletext >ram:debug.log 2>&1
   ```

2. After it hangs, press Ctrl+C to force exit

3. Check the output with:
   ```
   type ram:debug.log
   ```

## Debug Functions Added

- `src/main.c`: Startup sequence tracking
- `src/api.c`: Channel and page loading trace
- `src/gui.c`: Library opening and GUI initialization trace

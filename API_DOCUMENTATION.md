# Teletext API Documentation (api.teletext.ch)

## Overview

The **api.teletext.ch** provides access to Swiss teletext content in **original EP1 (encoded) format**. This allows you to retrieve and decode teletext pages as structured character data with full control information.

The examples below are based on the live API as observed on 2026-04-28. A few details differ from earlier assumptions:

- `/channels` currently returns channel `name` values in mixed or uppercase form, for example `SRF1`, `SRFzwei`, `RTSUn`, `RSILA1`
- `rubrics` are hierarchical and can contain nested `rubrics[]`
- page responses include a top-level `links[]` array with precomputed clickable link positions
- `txtLevel` currently appears under `ep1Info.data.ep1Format.txtLevel`

## Base URL

```
https://api.teletext.ch
```

## Endpoints

### 1. List Available Channels

**GET** `/channels`

Returns a list of available teletext channels with metadata.

**Response (JSON):**
```json
[
  {
    "name": "SRF1",
    "displayName": "SRF 1",
    "language": "de",
    "rubrics": [
      {
        "active": false,
        "name": "News",
        "pageNumber": 100,
        "rubrics": [
          {
            "active": false,
            "name": "Inland",
            "pageNumber": 104
          }
        ]
      },
      {
        "active": false,
        "name": "Sport",
        "pageNumber": 180
      }
    ],
    "aliases": ["SF1"]
  },
  ...
]
```

**Fields:**
- `name`: Channel identifier as returned by the service. In the live `/channels` response this is currently mixed or uppercase, for example `SRF1`, `SRFzwei`, `RTSUn`, `RSILA1`
- `displayName`: Human-readable channel name
- `language`: ISO 639-1 language code ("de", "fr", "it")
- `rubrics`: Array of page categories with `name`, `pageNumber`, `active`, and optionally nested `rubrics`
- `aliases`: Optional alternate channel identifiers

**Important compatibility note:**

The page endpoint examples still use lowercase channel paths such as `srf1`. If you consume `/channels`, normalize the returned `name` when constructing `/channels/{channel}/pages/{page_number}` requests.

**Recommended channel normalization rule:**

- convert the `name` returned by `/channels` to lowercase before building the page URL
- keep the original `displayName` and `language` for presentation in the UI
- keep `aliases[]` only for search or compatibility helpers, not as the primary request key unless you explicitly verify them against the page endpoint

Examples:

| `/channels` value | Request path value |
|-------------------|--------------------|
| `SRF1`            | `srf1`             |
| `SRFzwei`         | `srfzwei`          |
| `SRFInfo`         | `srfinfo`          |
| `RTSUn`           | `rtsun`            |
| `RTSDeux`         | `rtsdeux`          |
| `RSILA1`          | `rsila1`           |
| `RSILA2`          | `rsila2`           |

**Flattening nested rubrics for a GUI dropdown:**

The live API returns rubric trees. For a single dropdown, a client will usually flatten them into a list while preserving the original page number.

Example source structure:

```json
{
  "name": "News",
  "pageNumber": 100,
  "rubrics": [
    {
      "name": "Inland",
      "pageNumber": 104
    },
    {
      "name": "Ausland",
      "pageNumber": 130
    }
  ]
}
```

Possible flattened dropdown entries:

```json
[
  {
    "label": "News",
    "pageNumber": 100
  },
  {
    "label": "News / Inland",
    "pageNumber": 104
  },
  {
    "label": "News / Ausland",
    "pageNumber": 130
  }
]
```

Suggested traversal rule:

- emit the current rubric itself first
- recursively append each child rubric using `parent / child` labels
- preserve the original `pageNumber` of each rubric node
- do not assume a fixed tree depth

---

### 2. Get Teletext Page Content

**GET** `/channels/{channel}/pages/{page_number}`

Fetches the specified teletext page in EP1 (encoded) format.

**Parameters:**
- `channel`: Channel name (e.g., "srf1", "rtsun", "rtsila1")
- `page_number`: Teletext page number (e.g., 100, 250)

**Response (JSON):**
```json
{
  "channel": "srf1",
  "pageNumber": 100,
  "nextPage": 101,
  "subpages": [
    {
      "subpageNumber": 0,
      "ep1Info": {
        "createDate": "2026-04-26T13:12:52.0959305+02:00",
        "title": "P01",
        "data": {
          "fileInfo": {
            "lastModified": "2026-04-28T18:06:42.3662224Z"
          },
          "ep1Format": {
            "fileType": 254,
            "txtLevel": 1,
            "languageCode": 13,
            "attributeFlag": 0,
            "attributeLenght": "AAA=",
            "header": "ICAgICAgICAgICAgICBQMDEAAAAAAAAAAAAAAAAAICAgICAgICAgRA==",
            "content": "Bx0BHRdgcDBgcHAgcHAwIB0gICAgICAgICAgICAgICAgICAgICAgIAcdAR0Xb3AzajV6JX9wICAdAFRFTEVURVhU...",
            "commandRow": "Q09UTyAxMSAwMC45OSAgICAgICAgICAgICAgICAgICAgICAgICAgIA==",
            "controlCode": "AAA="
          },
          "contentText": "TELETEXT SRF 1 ..."
        }
      },
      "links": [
        {
          "page": 107,
          "row": 6,
          "col": 36,
          "width": 3,
          "height": 1,
          "text": "107"
        }
      ]
    }
  ],
  "metaData": {
    "statisticCategory": ["home"],
    "adCategory": ["home"],
    "subpageDisplayMode": "default"
  }
}
```

**Key Fields:**
- `channel`: The requested channel name
- `pageNumber`: The requested page number
- `nextPage`: Suggested next page to navigate to
- `subpages[]`: Array of subpages (usually 1 element per page)
  - `subpageNumber`: Subpage index (0 = first, etc.)
  - `ep1Info.data.ep1Format.header`: Base64-encoded header row (40 bytes)
  - `ep1Info.data.ep1Format.content`: Base64-encoded content rows (920 bytes = 23 rows × 40 bytes)
  - `ep1Info.data.ep1Format.commandRow`: Base64-encoded command/footer row (40 bytes)
  - `ep1Info.data.ep1Format.fileType`: EP1 file type, currently `254` in observed responses
  - `ep1Info.data.ep1Format.txtLevel`: Teletext level, currently `1`
  - `ep1Info.data.ep1Format.languageCode`: Numeric teletext language code
  - `ep1Info.data.ep1Format.attributeFlag`: Attribute flags for the page
  - `ep1Info.data.ep1Format.attributeLenght`: Base64-encoded attribute length field as returned by the API
  - `ep1Info.data.ep1Format.controlCode`: Additional control-code payload as returned by the API
  - `ep1Info.data.contentText`: Plain-text rendering of the page (for quick preview)
  - `links[]`: Optional precomputed clickable links with page number, row, column, width, height, and text
  - `metaData`: Additional metadata about the page and subpage presentation

---

## EP1 Format Structure

The EP1 (Eurotext Packet 1) format encodes a single teletext page as:

### Total Size: 1000 bytes (25 rows × 40 bytes/row)

| Component     | Size (bytes) | Rows   | Purpose |
|---------------|------------|--------|---------|
| Header        | 40         | Row 0  | Page identifier, date/time (MAG, ROW, PAGE fields) |
| Content       | 920        | 1–23   | Main page text and graphics data |
| CommandRow    | 40         | Row 24 | Status/navigation information |

### Row Structure (40 bytes each)

Each row contains:
- **Byte 0-39**: Character/control codes (0x00–0xFF)

**Control Codes (bytes 0x00–0x1F):**

| Code     | Hex   | Meaning |
|----------|-------|---------|
| Black    | 0x00  | Black text (foreground color = 0) |
| Red      | 0x01  | Red text |
| Green    | 0x02  | Green text |
| Yellow   | 0x03  | Yellow text |
| Blue     | 0x04  | Blue text |
| Magenta  | 0x05  | Magenta text |
| Cyan     | 0x06  | Cyan text |
| White    | 0x07  | White text |
| Conceal  | 0x18  | Conceal display (show as space) |
| Black BG | 0x1C  | Black background |
| New BG   | 0x1D  | Use current foreground color as background |
| Hold     | 0x1E  | Hold/repeat last mosaic character |
| Release  | 0x1F  | Release held character |
| Graphics | 0x10–0x17 | Switch to graphics mode (with color) |

**Text Codes (bytes 0x20–0x7E):**
- ASCII printable characters with parity bit (0x80 may be set for error correction)
- Strip parity with `& 0x7F` to get standard ASCII

**Mosaic/Graphics (bytes 0x20–0x3F in graphics mode):**
- Represent 2×3 block pixels
- Bits 0–5 control which pixels are filled
- Render using Unicode Braille patterns (U+2800–U+283F) or ASCII approximation

---

## Decoding Example

### 1. Fetch Page Data

```bash
curl -sS https://api.teletext.ch/channels/srf1/pages/100 -o pages/page100.json
```

If you start from the `/channels` response, normalize channel names before building the page URL. For example, `SRF1` becomes `srf1`.

### 2. Extract EP1 Components

```bash
jq -r '.subpages[0].ep1Info.data.ep1Format.header' pages/page100.json | base64 -d > header.bin
jq -r '.subpages[0].ep1Info.data.ep1Format.content' pages/page100.json | base64 -d > content.bin
jq -r '.subpages[0].ep1Info.data.ep1Format.commandRow' pages/page100.json | base64 -d > cmd.bin
cat header.bin content.bin cmd.bin > allrows.bin
```

### 3. Validate Sizes

```bash
wc -c header.bin content.bin cmd.bin allrows.bin
#  40 header.bin
# 920 content.bin
#  40 cmd.bin
#1000 allrows.bin
```

### 4. Interpret Rows

Each 40-byte chunk is one row:
```
Row  0: header.bin
Row  1-23: content.bin (in 40-byte chunks)
Row  24: commandRow.bin
```

### 5. Apply Parity & Decode

Strip parity bit (& 0x7F) from each byte and interpret:
- **0x00–0x1F**: Control codes (color, graphics mode, etc.)
- **0x20–0x7E**: ASCII text or mosaic patterns

---

## Usage Examples

### Fetch and Decode a Page

```bash
./decode_ep1.sh srf1 100 0
```

Output: Row index, 40 hex bytes, parity-stripped ASCII preview.

### Render with Colors and Mosaics

```bash
./render_ep1_ansi.sh srf1 100 0
```

Output: ANSI-colored terminal display with Unicode mosaic approximation.

### Use ASCII Mosaic Instead of Unicode

```bash
./render_ep1_ansi.sh --ascii-mosaic srf1 100 0
```

Output: Uses . : * # instead of Braille patterns (for fonts without Unicode support).

### Dump Raw Bytes

```bash
./render_ep1_ansi.sh --raw srf1 100 0
```

Output: Hex dump and component sizes (same format as decode_ep1.sh).

### Auto-Cycle Through Subpages

```bash
./render_ep1_ansi.sh --cycle --delay 2 srf1 100
```

Rotates through all available subpages (if multiple exist) with 2-second delays.

---

## Available Channels

| Name      | Display Name      | Language |
|-----------|-------------------|----------|
| SRF1      | SRF 1             | de       |
| SRFzwei   | SRF zwei          | de       |
| SRFInfo   | SRF Info          | de       |
| RTSUn     | RTS 1             | fr       |
| RTSDeux   | RTS 2             | fr       |
| RSILA1    | RSI LA 1          | it       |
| RSILA2    | RSI LA 2          | it       |

**Query all channels:**
```bash
curl -sS https://api.teletext.ch/channels | jq '.[] | {name, displayName, language}'
```

**Extract a flattened rubric list:**
```bash
curl -sS https://api.teletext.ch/channels | jq '.[] | {name, rubrics}'
```

---

## Response Timing & Rate Limits

- **Typical response time**: < 500ms
- **Rate limits**: Not documented; use reasonable polling intervals (1+ second between requests)
- **Availability**: Pages are updated in real-time as new teletext data arrives

---

## Error Handling

### Invalid Channel
```json
404 Not Found
```

### Invalid Page Number
```json
404 Not Found
```

### Invalid Subpage Index
The API will return the page; attempting to access a subpage index beyond the array length will result in a jq error if your script tries to decode it.

### HTTPS Requirement

The public API is HTTPS-only. On constrained or legacy clients, raw TCP access through `bsdsocket.library` is not sufficient by itself; you also need a TLS layer such as AmiSSL or a local TLS-terminating gateway.

---

## Level 1 Teletext Specification

The API serves **Level 1** teletext (basic standard):
- **Colors**: 8 colors (black, red, green, yellow, blue, magenta, cyan, white)
- **Text**: Full ASCII (0x20–0x7E)
- **Graphics**: 2×3 mosaic blocks (controlled by byte bits 0–5)
- **Special Features**: Conceal, hold, background color, parity bits
- **No Level 2+**: No DRCS (dynamically redefinable character sets), no advanced rendering modes

---

## Tools Provided

### `decode_ep1.sh`
Raw hexadecimal and ASCII dump of all 25 rows.
```bash
./decode_ep1.sh <channel> <page> [subpage_index]
```

### `render_ep1_ansi.sh`
Renders page with ANSI colors and mosaic graphics.
```bash
./render_ep1_ansi.sh [--raw] [--ascii-mosaic] [--cycle] [--delay SECONDS] <channel> <page> [subpage_index]
```

**Flags:**
- `--raw`: Hex dump mode (same as decode_ep1.sh)
- `--ascii-mosaic`: Use ASCII characters instead of Unicode Braille
- `--cycle`: Rotate through all subpages (requires terminal support for clear)
- `--delay SECONDS`: Delay between subpage updates (default 2)

---

## Notes

1. **Parity Bit**: Teletext encodes a parity bit in bit 7 of each byte. Strip it with `& 0x7F` to get the control/character value.

2. **Mosaic Rendering**: True teletext mosaic graphics are 2×3 pixel blocks. The tools approximate them using:
   - Unicode Braille patterns (default, requires font support)
   - ASCII characters . : * # (fallback)

3. **Clickable Links**: The live page response already contains `links[]` with row and column information. A client can either use these directly or derive links by scanning the decoded page for 3-digit page references.

4. **Rubric Trees**: Rubrics are hierarchical. A GUI client should usually flatten them for a dropdown while preserving the original parent/child structure in the underlying data.

5. **Conceal**: When conceal mode is active, text is transmitted but displayed as spaces (used for hidden spoilers/answers).

6. **Hold**: When hold is active, the last mosaic character is repeated if a space is encountered, creating solid blocks.

7. **Background Color**: By default, background is transparent (no color). Use 0x1D to set it to the current foreground color.

8. **Navigation**: Typically, each page includes `nextPage` metadata for automatic forward navigation.

---

## Sources & References

### EP1 Format & Teletext Standards

1. **ITU-R Recommendation BT.653-3: World System for Color Television**
   - Official teletext specification by the International Telecommunication Union
   - Defines Level 1, 2, and 3 teletext structure and encoding
   - [ITU-R BT.653 Official Document](https://www.itu.int/rec/R-REC-BT.653/en)
   - [ITU-R Recommendations Library](https://www.itu.int/rec/R-REC-BT.653/)

2. **Eurotext/EP1 Format**
   - EP1 (Eurotext Packet 1) is based on ITU-R BT.653 Level 1
   - Used in Switzerland by SRF, RTS, RSI for real-time teletext delivery
   - Structure: 40-byte rows, 25 rows per page (1000 bytes total)
   - References:
     - [Swiss Teletext Standards](https://www.srf.ch/) (operational reference)
     - [European Broadcasters Union (EBU) Teletext Resources](https://www.ebu.ch/)

3. **Teletext Character Sets & Graphics**
   - [Wikipedia: Teletext](https://en.wikipedia.org/wiki/Teletext) - General overview and history
   - [Teletext Graphics & Mosaic Blocks](https://en.wikipedia.org/wiki/Teletext#Graphics) - 2×3 mosaic encoding
   - Parity bit implementation: ITU-R BT.653 Section 2.1

4. **Unicode Character Encoding**
   - [Unicode Standard Braille Patterns (U+2800–U+283F)](https://en.wikipedia.org/wiki/Braille_Patterns)
   - [Unicode.org Braille Block](https://www.unicode.org/charts/PDF/U2800.pdf)
   - Used in this project for mosaic graphics approximation

### Implementation References

5. **ANSI Color Codes**
   - [ANSI X3.64 Escape Sequences](https://en.wikipedia.org/wiki/ANSI_escape_code#8-bit)
   - Used for terminal color rendering in `render_ep1_ansi.sh`

6. **Base64 Encoding**
   - [RFC 4648: The Base64 Data Encodings](https://tools.ietf.org/html/rfc4648)
   - Used by api.teletext.ch for EP1 component encoding

7. **JSON Format**
   - [RFC 7158: The JavaScript Object Notation (JSON) Data Interchange Format](https://tools.ietf.org/html/rfc7158)
   - API response structure

### Related Standards

8. **Level 1 Teletext Control Codes (ITU-R BT.653)**
   - Black, Red, Green, Yellow, Blue, Magenta, Cyan, White (0x00–0x07)
   - Graphics mode (0x10–0x17)
   - Conceal display (0x18)
   - Background color (0x1C–0x1D)
   - Hold/Release (0x1E–0x1F)

9. **Parity and Error Correction**
   - [ITU-R BT.653 Section 2: Parity Bit Usage](https://www.itu.int/rec/R-REC-BT.653/)
   - Odd parity enforcement for error detection

---

## See Also

- [Swedish Teletext Museum - Technical Documentation](https://www.telematikhistoria.se/)
- [Teletext Standard Implementations](https://en.wikipedia.org/wiki/Teletext#Standards_and_implementations)
- [Perl Documentation for Binary I/O](https://perldoc.perl.org/perlfunc#binmode)
- [GNU Base64 Utilities](https://www.gnu.org/software/coreutils/base64)

---

**Last Updated**: April 26, 2026  
**API Base**: https://api.teletext.ch  
**Workspace**: /home/mrp/dev/Amiga/AmiTeletext

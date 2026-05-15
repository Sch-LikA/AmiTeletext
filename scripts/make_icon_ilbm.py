#!/usr/bin/env python3
"""Generate AmiTeletext IFF ILBM icon files.

Creates two IFF ILBM files in the icons/ directory:
  icons/AmiTeletext-icon-normal.ilbm   – dark blue bg, white "100"
  icons/AmiTeletext-icon-selected.ilbm – inverted (white bg, dark text)

Both are 34×39, 3-plane (8-colour), ByteRun1 compressed, ready to be
imported into IconEdit on the Amiga to replace the current .info image.

Usage:
  python3 scripts/make_icon_ilbm.py
"""
import os
import struct

# ---------------------------------------------------------------------------
# Image size – matches icons/icon-amiga.ilbm for compatibility
# ---------------------------------------------------------------------------
W, H = 34, 39

# ---------------------------------------------------------------------------
# 8-colour palettes (3 planes)
# ---------------------------------------------------------------------------
PALETTE_NORMAL = [
    (0x00, 0x00, 0x66),   # 0 dark blue – background
    (0xFF, 0xFF, 0xFF),   # 1 white     – text / foreground
    (0xFF, 0xFF, 0x55),   # 2 yellow    (reserved)
    (0x00, 0x00, 0x00),   # 3 black     (reserved)
    (0xEE, 0x44, 0x44),   # 4 red       (reserved)
    (0x55, 0xDD, 0x55),   # 5 green     (reserved)
    (0x00, 0x44, 0xDD),   # 6 blue      (reserved)
    (0xEE, 0x99, 0x00),   # 7 orange    (reserved)
]

PALETTE_SELECTED = [
    (0xFF, 0xFF, 0xFF),   # 0 white     – background (inverted)
    (0x00, 0x00, 0x66),   # 1 dark blue – text (inverted)
    (0xFF, 0xFF, 0x55),
    (0x00, 0x00, 0x00),
    (0xEE, 0x44, 0x44),
    (0x55, 0xDD, 0x55),
    (0x00, 0x44, 0xDD),
    (0xEE, 0x99, 0x00),
]

# ---------------------------------------------------------------------------
# Pixel-font glyphs  (5 cols × 7 rows; 1 = foreground, 0 = background)
# Each glyph is scaled 2× at render time → 10 × 14 pixels on screen.
# ---------------------------------------------------------------------------
GLYPH_1 = [
    [0, 0, 1, 0, 0],
    [0, 1, 1, 0, 0],
    [0, 0, 1, 0, 0],
    [0, 0, 1, 0, 0],
    [0, 0, 1, 0, 0],
    [0, 0, 1, 0, 0],
    [0, 1, 1, 1, 0],
]

GLYPH_0 = [
    [0, 1, 1, 1, 0],
    [1, 0, 0, 0, 1],
    [1, 0, 0, 0, 1],
    [1, 0, 0, 0, 1],
    [1, 0, 0, 0, 1],
    [1, 0, 0, 0, 1],
    [0, 1, 1, 1, 0],
]

# Layout: char_w=10, gap=2 → 10+2+10+2+10 = 34 px (exact image width)
CHAR_W = 5 * 2   # 10 px per glyph at 2×
GAP_W  = 2       # pixels between glyphs


def make_pixels(bg: int, fg: int) -> list[list[int]]:
    """Build a W×H pixel grid using bg/fg colour indices."""
    pixels = [[bg] * W for _ in range(H)]

    y_off = (H - 7 * 2) // 2   # centre vertically: (39-14)//2 = 12

    def draw(glyph: list[list[int]], x_off: int) -> None:
        for gy, row in enumerate(glyph):
            for gx, p in enumerate(row):
                c = fg if p else bg
                for dy in range(2):
                    for dx in range(2):
                        y = y_off + gy * 2 + dy
                        x = x_off + gx * 2 + dx
                        if 0 <= y < H and 0 <= x < W:
                            pixels[y][x] = c

    draw(GLYPH_1, 0)
    draw(GLYPH_0, CHAR_W + GAP_W)
    draw(GLYPH_0, CHAR_W + GAP_W + CHAR_W + GAP_W)

    return pixels


# ---------------------------------------------------------------------------
# ByteRun1 (IFF ILBM) compression
# ---------------------------------------------------------------------------
def encode_byterun1(data: bytes) -> bytes:
    result = bytearray()
    i = 0
    n = len(data)
    while i < n:
        # Count identical bytes (run)
        j = i + 1
        while j < n and j - i < 128 and data[j] == data[i]:
            j += 1
        run_len = j - i

        if run_len >= 3:
            # Replicated run: emit -(run_len-1) as unsigned byte, then the byte
            result.append((-(run_len - 1)) & 0xFF)
            result.append(data[i])
            i += run_len
        else:
            # Literal run: gather non-run bytes
            k = i + 1
            while k < n and k - i < 128:
                # Stop before a worthwhile run of 3+
                m = k
                while m < n and m - k < 128 and data[m] == data[k]:
                    m += 1
                if m - k >= 3:
                    break
                k += 1
            lit_len = k - i
            result.append(lit_len - 1)
            result.extend(data[i:k])
            i = k
    return bytes(result)


# ---------------------------------------------------------------------------
# IFF ILBM writer
# ---------------------------------------------------------------------------
def _chunk(name: str, data: bytes) -> bytes:
    if len(data) % 2:
        data = data + b'\x00'   # pad to even size
    return name.encode('ascii') + struct.pack('>I', len(data)) + data


def pixels_to_ilbm(pixels: list[list[int]], palette: list[tuple],
                   width: int, height: int, n_planes: int = 3,
                   camg: int = 0x0000) -> bytes:
    row_bytes = ((width + 15) // 16) * 2   # word-aligned

    # Build BODY: for each row, compress each plane's bitplane row
    body = bytearray()
    for y in range(height):
        for plane in range(n_planes):
            row = bytearray(row_bytes)
            for x in range(width):
                ci = pixels[y][x]
                if (ci >> plane) & 1:
                    row[x // 8] |= 0x80 >> (x % 8)
            body += encode_byterun1(bytes(row))

    bmhd = struct.pack('>HHhhBBBBHBBHH',
        width, height,
        0, 0,            # x/y origin
        n_planes,
        0,               # masking: none
        1,               # compression: ByteRun1
        0,               # pad
        0,               # transparent colour index
        1, 1,            # aspect ratio
        width, height)   # page size

    cmap = b''.join(bytes(c) for c in palette)

    chunks = (_chunk('BMHD', bmhd) +
              _chunk('CAMG', struct.pack('>I', camg)) +
              _chunk('CMAP', cmap) +
              _chunk('BODY', bytes(body)))

    form_body = b'ILBM' + chunks
    return b'FORM' + struct.pack('>I', len(form_body)) + form_body


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
if __name__ == '__main__':
    os.makedirs('icons', exist_ok=True)

    for label, palette, bg, fg, out in [
        ('normal',   PALETTE_NORMAL,   0, 1, 'icons/AmiTeletext-icon-normal.ilbm'),
        ('selected', PALETTE_SELECTED, 0, 1, 'icons/AmiTeletext-icon-selected.ilbm'),
        # selected uses same pixel layout (palette itself is inverted)
    ]:
        pix = make_pixels(bg, fg)
        data = pixels_to_ilbm(pix, palette, W, H)
        with open(out, 'wb') as f:
            f.write(data)
        print(f"[{label}] {out}  ({len(data)} bytes)")

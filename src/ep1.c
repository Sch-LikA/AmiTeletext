/*
 * ep1.c — EP1 teletext page decoder
 *
 * EP1 is the binary wire format served by rts.ch and similar Swiss/French
 * public-broadcaster HTXT APIs.  A page arrives as three separate Base64
 * blobs:
 *
 *   header  — 40 bytes: row 0 (page number, time, headline)
 *   content — 920 bytes: rows 1-23 (23 body rows × 40 bytes)
 *   command — 40 bytes: row 24 (navigation / sub-page control)
 *
 * Each byte is a 7-bit teletext character or control code (ETS 300 706).
 * ep1_decode_page() decodes the blobs and calls ep1_prepare_page() which
 * walks every row and converts the raw bytes into AmittCell records ready
 * for gui_draw_page() to render.
 */

#include <ctype.h>
/*
 * Copyright 2026 Marcel Prisi
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <string.h>

#include "amiteletext.h"

/*
 * Map a single Base64 character to its 6-bit value.
 * Returns -2 for '=' (padding), -1 for any invalid character.
 */
static int ep1_base64_value(char ch)
{
    if (ch >= 'A' && ch <= 'Z')
    {
        return ch - 'A';
    }
    if (ch >= 'a' && ch <= 'z')
    {
        return ch - 'a' + 26;
    }
    if (ch >= '0' && ch <= '9')
    {
        return ch - '0' + 52;
    }
    if (ch == '+')
    {
        return 62;
    }
    if (ch == '/')
    {
        return 63;
    }
    if (ch == '=')
    {
        return -2;
    }
    return -1;
}

/*
 * Decode a NUL-terminated Base64 string into output[].
 * Whitespace (CR, LF, space, tab) is silently skipped — EP1 blobs from the
 * API may be line-wrapped.
 *
 * Returns the number of bytes written, or a negative AMITT_ERR_* code:
 *   AMITT_ERR_DECODE — invalid Base64 character encountered.
 *   AMITT_ERR_RANGE  — output[] too small for the decoded data.
 */
static int ep1_base64_decode(const char *input, UBYTE *output, int output_size)
{
    int accumulator;
    int bits;
    int written;

    accumulator = 0;
    bits = 0;
    written = 0;

    while (*input != '\0')
    {
        int value;

        if (*input == '\r' || *input == '\n' || *input == ' ' || *input == '\t')
        {
            ++input;
            continue;
        }

        value = ep1_base64_value(*input++);
        if (value == -1)
        {
            return AMITT_ERR_DECODE;
        }
        if (value == -2)
        {
            break;
        }

        accumulator = (accumulator << 6) | value;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            if (written >= output_size)
            {
                return AMITT_ERR_RANGE;
            }
            output[written++] = (UBYTE)((accumulator >> bits) & 0xFF);
        }
    }

    return written;
}

/*
 * Append a hyperlink region to page->links[], if capacity allows.
 * Silently drops the link when AMITT_MAX_LINKS is reached.
 */
static void ep1_add_link(AmittPage *page, UBYTE row, UBYTE col_start, UBYTE col_end, UWORD page_number)
{
    if (page->link_count >= AMITT_MAX_LINKS)
    {
        return;
    }

    page->links[page->link_count].row = row;
    page->links[page->link_count].col_start = col_start;
    page->links[page->link_count].col_end = col_end;
    page->links[page->link_count].page_number = page_number;
    page->link_count++;
}

/*
 * Decode an EP1 page from three NUL-terminated Base64 strings.
 *
 * header_b64  — must decode to exactly 40 bytes (row 0).
 * content_b64 — must decode to exactly 920 bytes (rows 1-23).
 * command_b64 — must decode to exactly 40 bytes (row 24).
 *
 * On success fills *page and calls ep1_prepare_page(); returns AMITT_OK.
 * Returns AMITT_ERR_DECODE if any blob is the wrong size or malformed.
 */
int ep1_decode_page(const char *header_b64, const char *content_b64, const char *command_b64, AmittPage *page)
{
    UBYTE header[64];
    UBYTE content[1024];
    UBYTE command[64];
    int header_length;
    int content_length;
    int command_length;
    int row;

    header_length = ep1_base64_decode(header_b64, header, sizeof(header));
    content_length = ep1_base64_decode(content_b64, content, sizeof(content));
    command_length = ep1_base64_decode(command_b64, command, sizeof(command));

    if (header_length != 40 || content_length != 920 || command_length != 40)
    {
        return AMITT_ERR_DECODE;
    }

    /* EP1 pages are always 25 rows of 40 bytes: header, 23 body rows, footer. */
    memcpy(page->rows[0], header, 40);
    /*
     * The EP1 header row embeds file-internal metadata that is not part of
     * the teletext display.  Bytes 14-16 hold the EP1 file title (e.g. "P01")
     * and byte 39 holds a format/language flag (e.g. 0x46 = 'F').  Clear
     * them so the header row renders as blank space.
     */
    page->rows[0][14] = 0x20;
    page->rows[0][15] = 0x20;
    page->rows[0][16] = 0x20;
    page->rows[0][39] = 0x20;
    for (row = 0; row < 23; ++row)
    {
        memcpy(page->rows[row + 1], content + (row * 40), 40);
    }
    memcpy(page->rows[24], command, 40);

    ep1_prepare_page(page);

    /* Overwrite the first three cells of row 0 with the actual page number
     * digits (zero-padded to three digits, e.g. "100", "200").
     *
     * The raw EP1 header bytes at columns 0-2 are Hamming-8/4 coded packet
     * address data — not printable ASCII.  ep1_prepare_page leaves them as
     * blank spaces; we substitute the correct digits so the viewer always
     * sees "100" rather than blanks.  Foreground (white) and background
     * (black) are already set correctly by ep1_prepare_page. */
    {
        UWORD pn = page->page_number;
        page->cells[0][0].ch   = (UBYTE)('0' + (pn / 100) % 10);
        page->cells[0][0].kind = AMITT_CELL_TEXT;
        page->cells[0][1].ch   = (UBYTE)('0' + (pn / 10) % 10);
        page->cells[0][1].kind = AMITT_CELL_TEXT;
        page->cells[0][2].ch   = (UBYTE)('0' + pn % 10);
        page->cells[0][2].kind = AMITT_CELL_TEXT;
    }

    return AMITT_OK;
}

/*
 * Convert the raw teletext bytes in page->rows[][] into renderable
 * AmittCell records in page->cells[][], and populate page->links[].
 *
 * This function implements the ETS 300 706 Level 1 state machine:
 *   - Control codes 0x00-0x1F are processed SET-AFTER (take effect from
 *     the next cell, never the current one).
 *   - Colour codes switch between text and mosaic graphics modes.
 *   - HOLD MOSAIC (0x1E) / RELEASE MOSAIC (0x1F) control the held char.
 *   - National Option Characters (NOC) are substituted from static tables
 *     keyed on page->language_code.
 *   - After the cell loop, all rows are scanned for 3-digit decimal runs
 *     which are registered as page navigation links.
 */
void ep1_prepare_page(AmittPage *page)
{
    int row;

    /*
     * National Option Characters (NOC) — ETS 300 706 Table 36.
     * 13 ASCII code points are redefined per national character subset.
     * The EP1 languageCode field selects the subset.
     * Substituted values are Latin-1 (ISO 8859-1) which AmigaOS fonts
     * supporting Latin-1 will render correctly via Text().
     *
     * noc_src[i]  — the teletext code point to replace
     * noc_dst[i]  — the Latin-1 replacement for the active subset
     */
    static const UBYTE noc_src[13] = {
        0x23, 0x24, 0x40, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F,
        0x60, 0x7B, 0x7C, 0x7D, 0x7E
    };

    /* French (languageCode 11 — rtsun, rtsdeux) */
    static const UBYTE noc_french[13] = {
        0xE9, 0xEF, 0xE0, 0xEB, 0xEA, 0xF9, 0xEE, 0x23,
        0xE8, 0xE2, 0xF4, 0xFB, 0xE7
        /* é    ï    à    ë    ê    ù    î    #
           è    â    ô    û    ç */
    };

    /* German (languageCode 13 — srf1, srfzwei, srfinfo) */
    static const UBYTE noc_german[13] = {
        0x23, 0x24, 0xA7, 0xC4, 0xD6, 0xDC, 0x5E, 0x5F,
        0xB0, 0xE4, 0xF6, 0xFC, 0xDF
        /* #    $    §    Ä    Ö    Ü    ^    _
           °    ä    ö    ü    ß */
    };

    /* Italian (languageCode TBD — rsila1, rsila2) */
    static const UBYTE noc_italian[13] = {
        0xA3, 0x24, 0xE9, 0xB0, 0xE7, 0xE9, 0x5E, 0x23,
        0xF9, 0xE0, 0xF2, 0xE8, 0xEC
        /* £    $    é    °    ç    é    ^    #
           ù    à    ò    è    ì */
    };

    const UBYTE *noc_dst = 0; /* null = no substitution */

    switch (page->language_code)
    {
        case 11: noc_dst = noc_french;  break;
        case 13: noc_dst = noc_german;  break;
        case 9:  noc_dst = noc_italian; break; /* provisional */
        default: noc_dst = 0; break;
    }

    page->link_count = 0;

    /*
     * Teletext rendering is a row-local state machine: colour, graphics mode,
     * conceal and hold/release all carry across cells until another control
     * code changes that state.
     */
    for (row = 0; row < 25; ++row)
    {
        int column;
        UBYTE fg;
        UBYTE bg;
        UBYTE graphics;
        UBYTE conceal;
        UBYTE hold;
        UBYTE held_code;

        fg = 7;
        bg = 0;
        graphics = 0;
        conceal = 0;
        hold = 0;
        held_code = 0x20;

        for (column = 0; column < 40; ++column)
        {
            AmittCell *cell;
            UBYTE code;

            cell = &page->cells[row][column];
            code = page->rows[row][column] & 0x7F;

            cell->fg = fg;
            cell->bg = bg;
            cell->kind = AMITT_CELL_TEXT;
            cell->ch = ' ';
            cell->mosaic_bits = 0;

            if (code <= 0x1F)
            {
                /*
                 * All control codes are SET-AFTER (ETS 300 706 §12.2):
                 * the byte at position N takes effect from N+1 onwards.
                 * Position N itself displays in the OLD foreground colour.
                 * Save state before updating so we can apply it to the cell.
                 */
                UBYTE old_fg       = fg;
                UBYTE old_graphics = graphics;
                UBYTE old_hold     = hold;
                UBYTE old_held     = held_code;

                if (code <= 0x07)
                {
                    fg = code;
                    graphics = 0;
                    conceal = 0;
                    hold = 0;
                    held_code = 0x20;
                }
                else if (code >= 0x10 && code <= 0x17)
                {
                    fg = (UBYTE)(code - 0x10);
                    graphics = 1;
                    conceal = 0;
                    hold = 0;
                    held_code = 0x20;
                }
                else if (code == 0x18)
                {
                    conceal = 1;
                }
                else if (code == 0x1C)
                {
                    bg = 0;
                }
                else if (code == 0x1D)
                {
                    bg = fg;
                }
                else if (code == 0x1E)
                {
                    hold = 1;
                    /*
                     * ETS 300 706 §12.2: the HOLD byte itself displays the
                     * held mosaic, regardless of whether hold was already
                     * active (old_hold may be 0 here).  Handle this as an
                     * explicit special case so the general condition below
                     * (which requires old_hold) does not suppress it.
                     */
                    if (old_graphics && old_held != 0x20)
                    {
                        cell->kind = AMITT_CELL_MOSAIC;
                        cell->mosaic_bits = (UBYTE)((old_held & 0x1F) | ((old_held & 0x40) >> 1));
                    }
                }
                else if (code == 0x1F)
                {
                    hold = 0;
                    held_code = 0x20;
                }

                /*
                 * Display: use old_fg (set-after).
                 * For colour-change codes (0x00-0x17) that arrive while
                 * hold is active, show the held mosaic in the old colour
                 * — e.g. a gCYN byte terminating a run of red mosaics.
                 * The HOLD byte (0x1E) is handled above separately.
                 */
                if (code != 0x1E && old_graphics && old_hold && old_held != 0x20)
                {
                    cell->kind = AMITT_CELL_MOSAIC;
                    cell->mosaic_bits = (UBYTE)((old_held & 0x1F) | ((old_held & 0x40) >> 1));
                }
                cell->fg = old_fg;
                cell->bg = bg;
                continue;
            }

            if (conceal)
            {
                continue;
            }

            if (graphics)
            {
                UBYTE draw_code;

                draw_code = code;
                if (draw_code == 0x20 && hold)
                {
                    draw_code = held_code;
                }

                if (draw_code != 0x20)
                {
                    held_code = draw_code;
                    cell->kind = AMITT_CELL_MOSAIC;
                    /*
                     * ETS 300 706: graphic chars 0x20-0x3F and 0x60-0x7F.
                     * Bits 0-4 are pixels P1-P5 directly.
                     * Bit 5 is ALWAYS 1 (printable marker) — NOT a pixel.
                     * Bit 6 is pixel P6 (bottom-right), mapped to bit 5.
                     */
                    cell->mosaic_bits = (UBYTE)((draw_code & 0x1F) | ((draw_code & 0x40) >> 1));
                }
                continue;
            }

            if (code >= 0x20 && code <= 0x7E)
            {
                /* Apply National Option Character substitution if active. */
                if (noc_dst != 0)
                {
                    int ni;
                    for (ni = 0; ni < 13; ++ni)
                    {
                        if (code == noc_src[ni])
                        {
                            code = noc_dst[ni];
                            break;
                        }
                    }
                }
                cell->ch = code;
            }
        }
    }

    /* Scan all rows including the command row (row 24) for 3-digit page links.
     * This is a fallback used when the JSON response carries no links[] array
     * (e.g. welcome page or locally loaded fixtures).  api_parse_page_json
     * will replace these with the precomputed API links when available. */
    for (row = 1; row < 25; ++row)
    {
        int column;

        column = 0;
        while (column < 40)
        {
            if (isdigit((unsigned char)page->cells[row][column].ch) &&
                (column == 0 || !isdigit((unsigned char)page->cells[row][column - 1].ch)))
            {
                int end;

                end = column;
                while (end < 40 && isdigit((unsigned char)page->cells[row][end].ch))
                {
                    ++end;
                }

                if (end - column == 3)
                {
                    UWORD page_number;
                    page_number = (UWORD)((page->cells[row][column].ch - '0') * 100 +
                                          (page->cells[row][column + 1].ch - '0') * 10 +
                                          (page->cells[row][column + 2].ch - '0'));
                    ep1_add_link(page, (UBYTE)row, (UBYTE)column, (UBYTE)(end - 1), page_number);
                }

                column = end;
                continue;
            }
            ++column;
        }
    }
}
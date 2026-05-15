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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <exec/lists.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <intuition/screens.h>
#include <intuition/gadgetclass.h>
#include <devices/inputevent.h>
#include <libraries/asl.h>
#include <libraries/gadtools.h>  /* kept for GadTools menus only */
#include <gadgets/chooser.h>
#include <gadgets/string.h>
#include <graphics/gfx.h>
#include <graphics/text.h>
#include <graphics/view.h>
#include <diskfont/diskfont.h>

#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/asl.h>
#include <proto/gadtools.h>   /* for menus: CreateMenusA, LayoutMenusA, etc. */
#include <proto/graphics.h>
#include <proto/diskfont.h>
#include <proto/chooser.h>
#include <proto/string.h>

#include "amiteletext.h"
#include "amitt_locale.h"
#include "bookmarks.h"

/*
 * Standard library bases.
 */
struct IntuitionBase *IntuitionBase = 0;
struct GfxBase *GfxBase = 0;
struct Library *GadToolsBase = 0;  /* menus only */
struct Library *DiskfontBase = 0;
struct Library *AslBase = 0;

/*
 * ReAction class library bases.
 * chooser.gadget: provides the DropDown chooser gadget.
 * string.gadget:  provides the enhanced string gadget.
 */
struct Library *ChooserBase = 0;
struct Library *StringBase  = 0;

enum
{
    GID_CHANNEL = 1,
    GID_RUBRIC,
    GID_PAGE,
    GID_PREV,
    GID_NEXT
};

typedef struct GuiContext
{
    struct Screen *screen;
    struct Window *window;
    struct Menu   *menus;

    /*
     * ReAction BOOPSI gadget objects.
     * These are Object * cast to struct Gadget * for AddGList/RemoveGList.
     */
    Object *channel_obj;         /* chooser.gadget — Channel dropdown    */
    Object *rubric_obj;          /* chooser.gadget — Rubric dropdown     */
    Object *page_obj;            /* string.gadget  — Page number field   */

    /* GadTools plain buttons for Prev/Next page navigation. */
    struct Gadget *gt_context;   /* GadTools list context (dummy head)   */
    struct Gadget *gt_prev;      /* BUTTON_KIND — Previous page          */
    struct Gadget *gt_next;      /* BUTTON_KIND — Next page              */

    /*
     * Exec Lists of AllocChooserNode nodes backing each chooser.
     * Must be detached from the gadget before being freed.
     */
    struct List channel_chooser_list;
    struct List rubric_chooser_list;

    APTR visual_info;            /* GadTools VisualInfo, used for menus  */
    struct TextFont *teletext_font;
    AmittApiContext *api;
    AmittChannel *channels;
    WORD channel_count;
    WORD current_channel;
    WORD current_rubric;
    AmittPage page;
    char page_string[8];
    char status[128];
    char channel_labels[AMITT_MAX_CHANNELS][64];
    char rubric_labels[AMITT_MAX_RUBRICS][AMITT_MAX_LABEL];
    STRPTR channel_label_ptrs[AMITT_MAX_CHANNELS + 1];
    STRPTR rubric_label_ptrs[AMITT_MAX_RUBRICS + 1];
    WORD render_left;
    WORD render_top;
    WORD cell_width;
    WORD cell_height;
    WORD baseline;
    WORD gadget_row_bottom;
    UBYTE teletext_pens[8];
    UBYTE teletext_pen_allocated[8];
    AmittBookmark bookmarks[AMITT_MAX_BOOKMARKS];
    WORD bookmark_count;
} GuiContext;

/* -------------------------------------------------------------------------
 * Bookmarks menu — file-scope statics shared with gui_rebuild_menus()
 * ---------------------------------------------------------------------- */

static char s_bm_slot_labels[AMITT_MAX_BOOKMARKS][40];

/* 23-entry NewMenu: File(6) + Bookmarks(14) + Help(2) + NM_END(1) */
static struct NewMenu s_new_menus[23] = {
    /* 0  */ { NM_TITLE, 0,           0,   0, 0, 0 },
    /* 1  */ { NM_ITEM,  0,           "O", 0, 0, (APTR)1  },
    /* 2  */ { NM_ITEM,  0,           "E", 0, 0, (APTR)4  },
    /* 3  */ { NM_ITEM,  0,           0,   0, 0, (APTR)5  },
    /* 4  */ { NM_ITEM,  NM_BARLABEL, 0,   0, 0, 0 },
    /* 5  */ { NM_ITEM,  0,           "Q", 0, 0, (APTR)2  },
    /* 6  */ { NM_TITLE, 0,           0,   0, 0, 0 },
    /* 7  */ { NM_ITEM,  0,           "B", 0, 0, (APTR)10 },
    /* 8  */ { NM_ITEM,  0,           "H", 0, 0, (APTR)12 },
    /* 9  */ { NM_ITEM,  NM_BARLABEL, 0,   0, 0, 0 },
    /* 10 */ { NM_ITEM,  0,           0,   0, 0, (APTR)20 },
    /* 11 */ { NM_ITEM,  0,           0,   0, 0, (APTR)21 },
    /* 12 */ { NM_ITEM,  0,           0,   0, 0, (APTR)22 },
    /* 13 */ { NM_ITEM,  0,           0,   0, 0, (APTR)23 },
    /* 14 */ { NM_ITEM,  0,           0,   0, 0, (APTR)24 },
    /* 15 */ { NM_ITEM,  0,           0,   0, 0, (APTR)25 },
    /* 16 */ { NM_ITEM,  0,           0,   0, 0, (APTR)26 },
    /* 17 */ { NM_ITEM,  0,           0,   0, 0, (APTR)27 },
    /* 18 */ { NM_ITEM,  NM_BARLABEL, 0,   0, 0, 0 },
    /* 19 */ { NM_ITEM,  0,           0,   0, 0, (APTR)11 },
    /* 20 */ { NM_TITLE, 0,           0,   0, 0, 0 },
    /* 21 */ { NM_ITEM,  0,           "?", 0, 0, (APTR)3  },
    /* 22 */ { NM_END,   0,           0,   0, 0, 0 }
};

/*
 * Rebuild (or build for the first time) the menu strip from s_new_menus.
 * Safe to call repeatedly — tears down the existing menu strip first.
 */
static void gui_rebuild_menus(GuiContext *ctx)
{
    WORD i;
    static const char *s_empty_slot = "(empty)";

    if (!GadToolsBase || !ctx->visual_info || !ctx->window)
        return;

    /* Detach and free existing menu strip. */
    if (ctx->menus)
    {
        ClearMenuStrip(ctx->window);
        FreeMenus(ctx->menus);
        ctx->menus = 0;
    }

    /* Fixed string labels. */
    s_new_menus[0].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_FILE);
    s_new_menus[1].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_OPEN);
    s_new_menus[2].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_EXPORT_TEXT);
    s_new_menus[3].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_EXPORT_ILBM);
    s_new_menus[5].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_QUIT);
    s_new_menus[6].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_BOOKMARKS);
    s_new_menus[7].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_BM_ADD);
    s_new_menus[8].nm_Label  = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_BM_SET_HOME);
    s_new_menus[19].nm_Label = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_BM_CLEAR);
    s_new_menus[20].nm_Label = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_HELP);
    s_new_menus[21].nm_Label = (STRPTR)amitt_locale_get(AMITT_MSG_MENU_ABOUT);

    /* Bookmark slot labels — filled from ctx->bookmarks[], greyed if empty. */
    for (i = 0; i < AMITT_MAX_BOOKMARKS; i++)
    {
        if (i < ctx->bookmark_count)
        {
            if (ctx->bookmarks[i].title[0] != '\0')
                snprintf(s_bm_slot_labels[i], sizeof(s_bm_slot_labels[i]),
                         "%s  p.%u  %s", ctx->bookmarks[i].channel,
                         (unsigned)ctx->bookmarks[i].page,
                         ctx->bookmarks[i].title);
            else
                snprintf(s_bm_slot_labels[i], sizeof(s_bm_slot_labels[i]),
                         "%s  p.%u", ctx->bookmarks[i].channel,
                         (unsigned)ctx->bookmarks[i].page);
            s_new_menus[10 + i].nm_Label = (STRPTR)s_bm_slot_labels[i];
            s_new_menus[10 + i].nm_Flags = 0;
        }
        else
        {
            s_new_menus[10 + i].nm_Label = (STRPTR)s_empty_slot;
            s_new_menus[10 + i].nm_Flags = NM_ITEMDISABLED;
        }
    }

    ctx->menus = CreateMenusA(s_new_menus, 0);
    if (ctx->menus)
    {
        if (LayoutMenusA(ctx->menus, ctx->visual_info, 0))
            SetMenuStrip(ctx->window, ctx->menus);
        else
        {
            FreeMenus(ctx->menus);
            ctx->menus = 0;
        }
    }
}

static void gui_set_status(GuiContext *ctx, const char *text)
{
    strncpy(ctx->status, text, sizeof(ctx->status) - 1);
    ctx->status[sizeof(ctx->status) - 1] = '\0';
}

/*
 * Open the teletext display font.
 *
 * Tries ENV:AMITELETEXT_FONT first (format: "name.font/size", e.g.
 * "topaz.font/8").  Falls back to topaz.font/8 which is always available
 * in ROM.  Sets ctx->teletext_font; caller must CloseFont() it.
 */
static void gui_open_font(GuiContext *ctx)
{
    struct TextAttr attr;
    char env_buf[64];
    char *slash;
    FILE *f;
    size_t len;
    UWORD env_size = 0;

    attr.ta_Style = FS_NORMAL;
    ctx->teletext_font = 0;

    /* Check ENV:AMITELETEXT_FONT for a user override. */
    f = fopen("ENV:AMITELETEXT_FONT", "r");
    if (f != 0)
    {
        env_buf[0] = '\0';
        if (fgets(env_buf, (int)sizeof(env_buf), f) != 0)
        {
            /* Strip trailing newline / whitespace. */
            len = strlen(env_buf);
            while (len > 0 && (env_buf[len-1] == '\n' || env_buf[len-1] == '\r' || env_buf[len-1] == ' '))
                env_buf[--len] = '\0';

            slash = strrchr(env_buf, '/');
            if (slash != 0 && slash != env_buf)
            {
                env_size = (UWORD)atoi(slash + 1);
                if (env_size >= 4 && env_size <= 100)
                {
                    *slash = '\0';
                    printf("GUI: Trying user font: %s/%u\n", env_buf, (unsigned)env_size);
                    fflush(stdout);

                    attr.ta_Name  = (STRPTR)env_buf;
                    attr.ta_YSize = env_size;
                    attr.ta_Flags = FPF_DISKFONT;
                    ctx->teletext_font = OpenDiskFont(&attr);
                    if (ctx->teletext_font == 0)
                    {
                        /* Try ROM copy (e.g. topaz). */
                        attr.ta_Flags = 0;
                        ctx->teletext_font = OpenFont(&attr);
                    }
                    if (ctx->teletext_font != 0)
                    {
                        fclose(f);
                        return;
                    }
                    printf("GUI: User font not found; falling back to topaz.font/8\n");
                    fflush(stdout);
                }
            }
        }
        fclose(f);
    }

    /* Default: topaz.font/8 — ROM font, supports full Latin-1.
     * Set ENV:AMITELETEXT_FONT to "MtA.font/10" for the teletext bitmap font
     * (no Latin-1 accented characters). */
    attr.ta_Name  = (STRPTR)"topaz.font";
    attr.ta_YSize = 8;
    attr.ta_Flags = 0;
    ctx->teletext_font = OpenFont(&attr);
}

static void gui_init_teletext_pens(GuiContext *ctx)
{
    static const ULONG colors[8][3] = {
        {0x00000000UL, 0x00000000UL, 0x00000000UL},
        {0xFFFFFFFFUL, 0x00000000UL, 0x00000000UL},
        {0x00000000UL, 0xFFFFFFFFUL, 0x00000000UL},
        {0xFFFFFFFFUL, 0xFFFFFFFFUL, 0x00000000UL},
        {0x00000000UL, 0x00000000UL, 0xFFFFFFFFUL},
        {0xFFFFFFFFUL, 0x00000000UL, 0xFFFFFFFFUL},
        {0x00000000UL, 0xFFFFFFFFUL, 0xFFFFFFFFUL},
        {0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL}
    };
    int index;

    /*
     * Use ObtainBestPenA for all 8 teletext colours.  Unlike ObtainPen with
     * PENF_EXCLUSIVE, ObtainBestPenA returns a reference-counted shared slot
     * and ReleasePen is guaranteed safe on all RTG drivers.
     *
     * For black (0) and white (7) we first try ObtainBestPenA with the exact
     * RGB; if that returns an obviously wrong shared pen (> 3) we fall back to
     * Workbench pen 1 (TEXTPEN = always dark) and pen 2 (SHINEPEN = always
     * light) which are guaranteed present on every public screen.
     */
    for (index = 0; index < 8; ++index)
    {
        LONG pen;
        ctx->teletext_pens[index] = (UBYTE)(index == 7 ? 2 : 1); /* safe fallback */
        ctx->teletext_pen_allocated[index] = 0;

        if (ctx->screen == 0 || ctx->screen->ViewPort.ColorMap == 0)
        {
            continue;
        }

        pen = ObtainBestPenA(ctx->screen->ViewPort.ColorMap,
                             colors[index][0],
                             colors[index][1],
                             colors[index][2],
                             0);
        printf("GUI: pen[%d] = %ld\n", index, pen);
        fflush(stdout);
        if (pen >= 0 && pen <= 255)
        {
            ctx->teletext_pens[index] = (UBYTE)pen;
            ctx->teletext_pen_allocated[index] = 1;
        }
    }
    printf("GUI: pens: black=%d white=%d\n",
           (int)ctx->teletext_pens[0], (int)ctx->teletext_pens[7]);
    fflush(stdout);
}

static void gui_release_teletext_pens(GuiContext *ctx)
{
    int index;

    if (ctx->screen == 0 || ctx->screen->ViewPort.ColorMap == 0)
    {
        return;
    }

    for (index = 0; index < 8; ++index)
    {
        if (ctx->teletext_pen_allocated[index])
        {
            ReleasePen(ctx->screen->ViewPort.ColorMap, (LONG)ctx->teletext_pens[index]);
            ctx->teletext_pen_allocated[index] = 0;
        }
    }
}

/*
 * Convert a UTF-8 string to ISO 8859-1 (Latin-1) in-place in dst.
 * Characters outside the Latin-1 range (U+0100 and above) are replaced
 * with '?'.  Multi-byte sequences that are incomplete or invalid are
 * each replaced with '?'.
 */
static void utf8_to_latin1(char *dst, const char *src, size_t dst_size)
{
    size_t out = 0;
    const unsigned char *s = (const unsigned char *)src;

    if (!dst_size) return;

    while (*s && out < dst_size - 1)
    {
        unsigned int cp;

        if (*s < 0x80)
        {
            cp = *s++;
        }
        else if ((*s & 0xE0) == 0xC0 && s[1] && (s[1] & 0xC0) == 0x80)
        {
            cp = ((unsigned int)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
            s += 2;
        }
        else if ((*s & 0xF0) == 0xE0 && s[1] && (s[1] & 0xC0) == 0x80
                                      && s[2] && (s[2] & 0xC0) == 0x80)
        {
            cp = ((unsigned int)(s[0] & 0x0F) << 12)
               | ((unsigned int)(s[1] & 0x3F) <<  6)
               |  (unsigned int)(s[2] & 0x3F);
            s += 3;
        }
        else
        {
            cp = '?';
            s++;
        }

        dst[out++] = (cp <= 0xFF) ? (char)(unsigned char)cp : '?';
    }
    dst[out] = '\0';
}

static void gui_build_channel_labels(GuiContext *ctx)
{
    WORD index;
    char disp[96];
    for (index = 0; index < ctx->channel_count; ++index)
    {
        utf8_to_latin1(disp, ctx->channels[index].display_name, sizeof(disp));
        snprintf(ctx->channel_labels[index], sizeof(ctx->channel_labels[index]), "%s [%s]",
                 disp, ctx->channels[index].language);
        ctx->channel_label_ptrs[index] = (STRPTR)ctx->channel_labels[index];
    }
    ctx->channel_label_ptrs[ctx->channel_count] = 0;
}

static void gui_build_rubric_labels(GuiContext *ctx)
{
    AmittChannel *channel;
    WORD index;

    channel = &ctx->channels[ctx->current_channel];
    for (index = 0; index < channel->rubric_count; ++index)
    {
        utf8_to_latin1(ctx->rubric_labels[index], channel->rubrics[index].name,
                       sizeof(ctx->rubric_labels[index]));
        ctx->rubric_label_ptrs[index] = (STRPTR)ctx->rubric_labels[index];
    }
    ctx->rubric_label_ptrs[channel->rubric_count] = 0;
}

static WORD gui_chooser_popup_width(STRPTR *labels, WORD char_width, WORD min_width, WORD max_width)
{
    WORD max_chars;
    WORD index;

    max_chars = 0;
    for (index = 0; labels[index] != 0; ++index)
    {
        WORD length;
        length = (WORD)strlen((const char *)labels[index]);
        if (length > max_chars)
            max_chars = length;
    }

    min_width = (WORD)(max_chars * char_width + 24);
    if (min_width > max_width)
        min_width = max_width;
    return min_width;
}

/*
 * Build an Exec List of chooser nodes from a NULL-terminated STRPTR array.
 */
static void gui_build_chooser_list(struct List *list, STRPTR *labels)
{
    STRPTR *p;
    /* Initialise the Exec List manually — NewList may not be available as a
     * library call in all NDK versions; this is the canonical expansion. */
    list->lh_Head     = (struct Node *)&list->lh_Tail;
    list->lh_Tail     = 0;
    list->lh_TailPred = (struct Node *)&list->lh_Head;
    for (p = labels; *p != 0; ++p)
    {
        struct Node *node = AllocChooserNode(CNA_Text, (ULONG)*p, TAG_DONE);
        if (node != 0)
            AddTail(list, node);
    }
}

/*
 * Free all nodes in a chooser List built by gui_build_chooser_list.
 * The list must already be detached from any gadget before calling.
 */
static void gui_free_chooser_list(struct List *list)
{
    struct Node *node;
    struct Node *next;
    node = list->lh_Head;
    while (node->ln_Succ != 0)
    {
        next = node->ln_Succ;
        Remove(node);
        FreeChooserNode(node);
        node = next;
    }
}

static void gui_sync_page_gadget(GuiContext *ctx, UWORD page_number)
{
    struct TagItem tags[2];

    snprintf(ctx->page_string, sizeof(ctx->page_string), "%03u", (unsigned int)page_number);
    if (ctx->page_obj != 0 && ctx->window != 0)
    {
        tags[0].ti_Tag  = STRINGA_TextVal;
        tags[0].ti_Data = (ULONG)ctx->page_string;
        tags[1].ti_Tag  = TAG_DONE;
        tags[1].ti_Data = 0;
        SetGadgetAttrsA((struct Gadget *)ctx->page_obj, ctx->window, 0, tags);
        /* SetGadgetAttrsA updates internal state but does not repaint a BOOPSI
         * gadget; RefreshGList is required to push the new text to the screen. */
        RefreshGList((struct Gadget *)ctx->page_obj, ctx->window, 0, 1);
    }
}

static UWORD gui_page_from_string(GuiContext *ctx)
{
    LONG value;
    value = atol(ctx->page_string);
    if (value < 100)
    {
        value = 100;
    }
    if (value > 899)
    {
        value = 899;
    }
    return (UWORD)value;
}

static void gui_draw_mosaic_cell(struct RastPort *rp, WORD x, WORD y, WORD width, WORD height, UBYTE bits)
{
    WORD half_width;
    WORD third_height;
    WORD left;
    WORD right;
    WORD top;
    WORD middle;
    WORD bottom;

    half_width = width / 2;
    third_height = height / 3;
    left = x;
    right = x + half_width;
    top = y;
    middle = y + third_height;
    bottom = y + third_height * 2;

    /*
     * ETS 300 706 row-major layout (after correct bit extraction in ep1.c):
     *   bit 0 = P1 top-left    bit 1 = P2 top-right
     *   bit 2 = P3 mid-left    bit 3 = P4 mid-right
     *   bit 4 = P5 bot-left    bit 5 = P6 bot-right
     */
    if (bits & 0x01) RectFill(rp, left,  top,    right - 1,       middle - 1);
    if (bits & 0x02) RectFill(rp, right, top,    x + width - 1,  middle - 1);
    if (bits & 0x04) RectFill(rp, left,  middle, right - 1,       bottom - 1);
    if (bits & 0x08) RectFill(rp, right, middle, x + width - 1,  bottom - 1);
    if (bits & 0x10) RectFill(rp, left,  bottom, right - 1,       y + height - 1);
    if (bits & 0x20) RectFill(rp, right, bottom, x + width - 1,  y + height - 1);
}

static UBYTE gui_pen_value(const GuiContext *ctx, UBYTE index, BOOL use_screen_pens)
{
    return use_screen_pens ? ctx->teletext_pens[index & 0x07] : (index & 0x07);
}

static void gui_render_page_rows(const GuiContext *ctx, struct RastPort *rp,
                                 WORD render_left, WORD render_top,
                                 BOOL use_screen_pens)
{
    WORD row;
    WORD render_y;

    SetDrMd(rp, JAM1);
    render_y = render_top;

    for (row = 1; row < 24; ++row)  /* row 0 is header, row 24 is command */
    {
        WORD column;
        WORD dh_col;
        BOOL is_phantom = FALSE;
        BOOL is_double_h = FALSE;
        WORD row_height = ctx->cell_height;

        if (row > 0)
        {
            for (dh_col = 0; dh_col < 40; ++dh_col)
            {
                if ((ctx->page.rows[row - 1][dh_col] & 0x7F) == 0x0D)
                {
                    is_phantom = TRUE;
                    break;
                }
            }
        }
        if (is_phantom)
            continue;

        {
            WORD dh_start_col = 40;

            for (dh_col = 0; dh_col < 40; ++dh_col)
            {
                if ((ctx->page.rows[row][dh_col] & 0x7F) == 0x0D)
                {
                    is_double_h = TRUE;
                    dh_start_col = dh_col;
                    row_height = (WORD)(ctx->cell_height * 2);
                    break;
                }
            }

            for (column = 0; column < 39; ++column)
            {
                AmittCell *cell;
                WORD x;
                WORD y;
                WORD text_baseline;
                WORD source_col;
                BOOL col_is_dh;

                source_col = (WORD)(column + 1);
                col_is_dh = (BOOL)(is_double_h && source_col >= dh_start_col);

                cell = (AmittCell *)&ctx->page.cells[row][source_col];
                x = render_left + (column * ctx->cell_width);
                y = render_y;

                SetAPen(rp, gui_pen_value(ctx, cell->bg, use_screen_pens));
                RectFill(rp, x, y, x + ctx->cell_width - 1, y + row_height - 1);
                SetAPen(rp, gui_pen_value(ctx, cell->fg, use_screen_pens));

                if (cell->kind == AMITT_CELL_MOSAIC)
                {
                    gui_draw_mosaic_cell(rp, x, y, ctx->cell_width, ctx->cell_height, cell->mosaic_bits);
                }
                else if (cell->ch >= 0x20)
                {
                    char glyph;
                    glyph = (char)cell->ch;

                    text_baseline = col_is_dh ?
                        (WORD)((row_height - ctx->cell_height) / 2 + ctx->baseline) :
                        ctx->baseline;
                    if (col_is_dh)
                        SetSoftStyle(rp, FSF_BOLD, FSF_BOLD);
                    Move(rp, x, y + text_baseline);
                    Text(rp, (STRPTR)&glyph, 1);
                    if (col_is_dh)
                        SetSoftStyle(rp, FS_NORMAL, FSF_BOLD);
                }
            }
        }

        render_y = (WORD)(render_y + row_height);
    }
}

/*
 * Render the current teletext page into the window.
 *
 * Layout (top to bottom):
 *   - Gadget bar        (ctx->gadget_row_bottom pixels high)
 *   - 24 content rows   (rows 0-23; row 24 is the EP1 command row, not shown)
 *   - Status bar        (18 px strip at the bottom border)
 *
 * Each content row is ctx->cell_height pixels tall, except rows that contain
 * a 0x0D double-height code which occupy 2*cell_height.  The row immediately
 * below a double-height row is its "phantom" bottom half and is skipped.
 *
 * Colour model:
 *   - 8 teletext colours (0=black … 7=white) mapped to Workbench pens via
 *     ObtainBestPenA at window-open time (ctx->teletext_pens[]).
 *   - Background filled with RectFill + APen before each glyph so JAM1 text
 *     drawing leaves the background untouched.
 *
 * Must be called with the window open and a valid RastPort.
 */
static void gui_draw_page(GuiContext *ctx)
{
    struct RastPort *rp;

    if (ctx->window == 0)
    {
        return;
    }

    rp = ctx->window->RPort;
    if (ctx->teletext_font != 0)
    {
        SetFont(rp, ctx->teletext_font);
    }

    ctx->cell_width = rp->Font->tf_XSize;
    ctx->cell_height = rp->Font->tf_YSize;
    if (ctx->cell_height < 8)
    {
        ctx->cell_height = 8;
    }
    ctx->baseline = rp->TxBaseline;

    /* render_top is fixed by the gadget bar height computed at window-open time. */
    ctx->render_top = ctx->gadget_row_bottom;

    /* Keep the teletext area flush left. The window is shrunk after opening
     * to the exact 40-column content width, so centering only creates a
     * useless left gutter. */
    ctx->render_left = ctx->window->BorderLeft;

    printf("DRAW: render_top=%d render_left=%d cell=%dx%d baseline=%d\n",
           (int)ctx->render_top, (int)ctx->render_left,
           (int)ctx->cell_width, (int)ctx->cell_height, (int)ctx->baseline);
    fflush(stdout);

    /* Fill the entire window inner area with teletext black so the Workbench
     * grey never shows through — both outside and inside the content block. */
    SetAPen(rp, ctx->teletext_pens[0]);
    RectFill(rp,
             ctx->window->BorderLeft,
             ctx->gadget_row_bottom,
             ctx->window->Width - ctx->window->BorderRight - 1,
             ctx->window->Height - ctx->window->BorderBottom - 22);

    /* JAM1 text rendering and row painting are shared with off-screen export. */
    gui_render_page_rows(ctx, rp, ctx->render_left, ctx->render_top, TRUE);

    /*
     * Status bar — drawn in the bottom 18px strip inside the window border.
     * White background, black text, clipped to available width.
     */
    {
        WORD sb_left;
        WORD sb_right;
        WORD sb_top;
        WORD sb_bottom;
        LONG status_len;
        LONG max_chars;

        sb_left = (WORD)(ctx->window->BorderLeft + 4);
        sb_right = (WORD)(ctx->window->Width - ctx->window->BorderRight - 4);
        sb_top = (WORD)(ctx->window->Height - ctx->window->BorderBottom - 18);
        sb_bottom = (WORD)(ctx->window->Height - ctx->window->BorderBottom - 2);

        SetAPen(rp, ctx->teletext_pens[7]);
        RectFill(rp, sb_left, sb_top, sb_right, sb_bottom);
        SetAPen(rp, ctx->teletext_pens[0]);
        Move(rp, sb_left + 4, sb_bottom - 4);

        /* Clip status text so it never overruns the right window border. */
        status_len = (LONG)strlen(ctx->status);
        max_chars = (LONG)((sb_right - sb_left - 8) / ctx->cell_width);
        if (max_chars < 0) max_chars = 0;
        if (status_len > max_chars) status_len = max_chars;
        Text(rp, (STRPTR)ctx->status, status_len);
    }
}

static void gui_refresh(GuiContext *ctx)
{
    gui_draw_page(ctx);
}

static WORD gui_page_pixel_height(const GuiContext *ctx)
{
    WORD row;
    WORD total_height;

    total_height = 0;
    for (row = 1; row < 24; ++row)
    {
        WORD dh_col;
        BOOL is_phantom;
        BOOL is_double_h;
        WORD row_height;

        is_phantom = FALSE;
        if (row > 0)
        {
            for (dh_col = 0; dh_col < 40; ++dh_col)
            {
                if ((ctx->page.rows[row - 1][dh_col] & 0x7F) == 0x0D)
                {
                    is_phantom = TRUE;
                    break;
                }
            }
        }
        if (is_phantom)
            continue;

        is_double_h = FALSE;
        row_height = ctx->cell_height;
        for (dh_col = 0; dh_col < 40; ++dh_col)
        {
            if ((ctx->page.rows[row][dh_col] & 0x7F) == 0x0D)
            {
                is_double_h = TRUE;
                break;
            }
        }
        if (is_double_h)
            row_height = (WORD)(ctx->cell_height * 2);

        total_height = (WORD)(total_height + row_height);
    }

    return total_height;
}

static void gui_write_be16(FILE *handle, UWORD value)
{
    fputc((int)((value >> 8) & 0xFF), handle);
    fputc((int)(value & 0xFF), handle);
}

static void gui_write_be32(FILE *handle, ULONG value)
{
    fputc((int)((value >> 24) & 0xFF), handle);
    fputc((int)((value >> 16) & 0xFF), handle);
    fputc((int)((value >> 8) & 0xFF), handle);
    fputc((int)(value & 0xFF), handle);
}

static void gui_write_id(FILE *handle, const char *id)
{
    fwrite(id, 1, 4, handle);
}

static int gui_export_page_ilbm(GuiContext *ctx, const char *filename)
{
    static const UBYTE cmap[8][3] = {
        { 0x00, 0x00, 0x00 },
        { 0xFF, 0x00, 0x00 },
        { 0x00, 0xFF, 0x00 },
        { 0xFF, 0xFF, 0x00 },
        { 0x00, 0x00, 0xFF },
        { 0xFF, 0x00, 0xFF },
        { 0x00, 0xFF, 0xFF },
        { 0xFF, 0xFF, 0xFF }
    };
    FILE *handle;
    struct BitMap bitmap;
    struct RastPort rp;
    WORD width;
    WORD height;
    WORD bytes_per_row;
    ULONG body_size;
    ULONG form_size;
    PLANEPTR planes[3];
    UBYTE plane;
    WORD y;

    if (ctx->window == 0)
    {
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_NO_WINDOW_EXPORT));
        gui_refresh(ctx);
        return AMITT_ERR_UNAVAILABLE;
    }

    width = (WORD)(ctx->cell_width * 39);
    height = gui_page_pixel_height(ctx);
    bytes_per_row = (WORD)(((width + 15) >> 4) << 1);
    body_size = (ULONG)(bytes_per_row * 3 * height);
    form_size = 4 + (8 + 20) + (8 + 24) + (8 + body_size);

    InitBitMap(&bitmap, 3, width, height);
    for (plane = 0; plane < 3; ++plane)
    {
        planes[plane] = AllocRaster((ULONG)width, (ULONG)height);
        if (planes[plane] == 0)
        {
            UBYTE free_plane;
            for (free_plane = 0; free_plane < plane; ++free_plane)
                FreeRaster(planes[free_plane], (ULONG)width, (ULONG)height);
            gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_NO_MEMORY_ILBM));
            gui_refresh(ctx);
            return AMITT_ERR_RANGE;
        }
        bitmap.Planes[plane] = planes[plane];
    }

    InitRastPort(&rp);
    rp.BitMap = &bitmap;
    if (ctx->teletext_font != 0)
        SetFont(&rp, ctx->teletext_font);
    SetRast(&rp, 0);
    gui_render_page_rows(ctx, &rp, 0, 0, FALSE);

    handle = fopen(filename, "wb");
    if (handle == 0)
    {
        for (plane = 0; plane < 3; ++plane)
            FreeRaster(planes[plane], (ULONG)width, (ULONG)height);
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_CANNOT_CREATE_ILBM));
        gui_refresh(ctx);
        return AMITT_ERR_IO;
    }

    gui_write_id(handle, "FORM");
    gui_write_be32(handle, form_size);
    gui_write_id(handle, "ILBM");

    gui_write_id(handle, "BMHD");
    gui_write_be32(handle, 20);
    gui_write_be16(handle, (UWORD)width);
    gui_write_be16(handle, (UWORD)height);
    gui_write_be16(handle, 0);
    gui_write_be16(handle, 0);
    fputc(3, handle);  /* 3 bitplanes => 8 colors */
    fputc(0, handle);  /* masking */
    fputc(0, handle);  /* compression */
    fputc(0, handle);  /* pad1 */
    gui_write_be16(handle, 0);
    fputc(10, handle); /* xAspect */
    fputc(11, handle); /* yAspect */
    gui_write_be16(handle, (UWORD)width);
    gui_write_be16(handle, (UWORD)height);

    gui_write_id(handle, "CMAP");
    gui_write_be32(handle, 24);
    fwrite(cmap, 1, 24, handle);

    gui_write_id(handle, "BODY");
    gui_write_be32(handle, body_size);
    for (y = 0; y < height; ++y)
    {
        for (plane = 0; plane < 3; ++plane)
        {
            fwrite(bitmap.Planes[plane] + (y * bytes_per_row), 1,
                   (size_t)bytes_per_row, handle);
        }
    }

    fclose(handle);
    for (plane = 0; plane < 3; ++plane)
        FreeRaster(planes[plane], (ULONG)width, (ULONG)height);

    gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_EXPORTED_ILBM));
    gui_refresh(ctx);
    return AMITT_OK;
}

static void gui_compose_requester_path(char *path, size_t path_size,
                                       const char *drawer, const char *file)
{
    int drawer_length;

    strncpy(path, drawer, path_size - 1);
    path[path_size - 1] = '\0';

    drawer_length = (int)strlen(path);
    if (drawer_length > 0 && path[drawer_length - 1] != '/' && path[drawer_length - 1] != ':')
        strncat(path, "/", path_size - 1 - strlen(path));

    strncat(path, file, path_size - 1 - strlen(path));
}

static int gui_export_page_text(GuiContext *ctx, const char *filename)
{
    FILE *handle;
    WORD row;

    handle = fopen(filename, "w");
    if (handle == 0)
    {
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_CANNOT_CREATE_TEXT));
        gui_refresh(ctx);
        return AMITT_ERR_IO;
    }

    for (row = 1; row < 24; ++row)
    {
        char line[40];
        int column;
        int last_non_space;

        for (column = 0; column < 39; ++column)
        {
            WORD source_col = (WORD)(column + 1);
            const AmittCell *cell = &ctx->page.cells[row][source_col];

            if (cell->kind == AMITT_CELL_TEXT && cell->ch >= 0x20)
                line[column] = (char)cell->ch;
            else
                line[column] = ' ';
        }

        last_non_space = 38;
        while (last_non_space >= 0 && line[last_non_space] == ' ')
            --last_non_space;

        if (last_non_space >= 0)
            fwrite(line, 1, (size_t)(last_non_space + 1), handle);
        fputc('\n', handle);
    }

    fclose(handle);
    gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_EXPORTED_TEXT));
    gui_refresh(ctx);
    return AMITT_OK;
}

static void gui_export_text_requester(GuiContext *ctx)
{
    struct FileRequester *freq;

    if (!AslBase)
    {
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_ASL_UNAVAILABLE));
        gui_refresh(ctx);
        return;
    }

    freq = AllocAslRequest(ASL_FileRequest, 0);
    if (freq)
    {
        struct TagItem tags[6];
        char initial_file[32];

        snprintf(initial_file, sizeof(initial_file), "P%03u.txt",
                 (unsigned int)ctx->page.page_number);

        tags[0].ti_Tag  = ASLFR_TitleText;
        tags[0].ti_Data = (ULONG)amitt_locale_get(AMITT_MSG_EXPORT_TEXT_TITLE);
        tags[1].ti_Tag  = ASLFR_DoSaveMode;
        tags[1].ti_Data = TRUE;
        tags[2].ti_Tag  = ASLFR_InitialFile;
        tags[2].ti_Data = (ULONG)initial_file;
        tags[3].ti_Tag  = ASLFR_InitialDrawer;
        tags[3].ti_Data = (ULONG)"PROGDIR:";
        tags[4].ti_Tag  = ASLFR_RejectIcons;
        tags[4].ti_Data = TRUE;
        tags[5].ti_Tag  = TAG_DONE;
        tags[5].ti_Data = 0;

        if (AslRequest(freq, tags))
        {
            char full_path[512];
            gui_compose_requester_path(full_path, sizeof(full_path),
                                       (const char *)freq->fr_Drawer,
                                       (const char *)freq->fr_File);
            gui_export_page_text(ctx, full_path);
        }

        FreeAslRequest(freq);
    }
}

static void gui_export_ilbm_requester(GuiContext *ctx)
{
    struct FileRequester *freq;

    if (!AslBase)
    {
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_ASL_UNAVAILABLE));
        gui_refresh(ctx);
        return;
    }

    gui_refresh(ctx);

    freq = AllocAslRequest(ASL_FileRequest, 0);
    if (freq)
    {
        struct TagItem tags[6];
        char initial_file[32];

        snprintf(initial_file, sizeof(initial_file), "P%03u.ilbm",
                 (unsigned int)ctx->page.page_number);

        tags[0].ti_Tag  = ASLFR_TitleText;
        tags[0].ti_Data = (ULONG)amitt_locale_get(AMITT_MSG_EXPORT_ILBM_TITLE);
        tags[1].ti_Tag  = ASLFR_DoSaveMode;
        tags[1].ti_Data = TRUE;
        tags[2].ti_Tag  = ASLFR_InitialFile;
        tags[2].ti_Data = (ULONG)initial_file;
        tags[3].ti_Tag  = ASLFR_InitialDrawer;
        tags[3].ti_Data = (ULONG)"PROGDIR:";
        tags[4].ti_Tag  = ASLFR_RejectIcons;
        tags[4].ti_Data = TRUE;
        tags[5].ti_Tag  = TAG_DONE;
        tags[5].ti_Data = 0;

        if (AslRequest(freq, tags))
        {
            char full_path[512];
            gui_compose_requester_path(full_path, sizeof(full_path),
                                       (const char *)freq->fr_Drawer,
                                       (const char *)freq->fr_File);
            gui_export_page_ilbm(ctx, full_path);
        }

        FreeAslRequest(freq);
    }
}

static int gui_load_file(GuiContext *ctx, const char *filename)
{
    static char buffer[AMITT_JSON_BUFFER];
    FILE *handle;
    size_t read_bytes;
    static AmittPage loaded_page;
    int result;

    handle = fopen(filename, "rb");
    if (handle == 0)
    {
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_CANNOT_OPEN_FILE));
        gui_refresh(ctx);
        return AMITT_ERR_IO;
    }

    read_bytes = fread(buffer, 1, sizeof(buffer) - 1, handle);
    fclose(handle);

    if (read_bytes == 0)
    {
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_FILE_EMPTY));
        gui_refresh(ctx);
        return AMITT_ERR_IO;
    }

    buffer[read_bytes] = '\0';

    /*
     * Try parsing as an API-format JSON file with nested ep1Format structure.
     * This is the same format as the live Teletext API returns.
     */
    result = api_parse_page_json(buffer, &loaded_page);
    if (result == AMITT_OK)
    {
        ctx->page = loaded_page;
        gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_LOADED_FILE));
        gui_refresh(ctx);
        return AMITT_OK;
    }

    gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_PARSE_FAILED));
    gui_refresh(ctx);
    return result;
}

/*
 * Switch to a channel by index, updating ctx->current_channel and
 * refreshing the channel + rubric chooser gadgets in-place.
 * No-op if ci is already the current channel or is out of range.
 */
static void gui_switch_channel(GuiContext *ctx, WORD ci)
{
    struct TagItem ctags[3];
    struct TagItem rtags[4];
    WORD sf_w, popup_w;

    if (ci < 0 || ci >= ctx->channel_count || ci == ctx->current_channel)
        return;

    ctx->current_channel = ci;
    gui_build_rubric_labels(ctx);
    ctx->current_rubric = 0;
    gui_free_chooser_list(&ctx->rubric_chooser_list);
    gui_build_chooser_list(&ctx->rubric_chooser_list, ctx->rubric_label_ptrs);

    sf_w = (ctx->screen->RastPort.Font != 0)
               ? (WORD)ctx->screen->RastPort.Font->tf_XSize : 8;
    popup_w = gui_chooser_popup_width(
                  ctx->rubric_label_ptrs, sf_w,
                  ((struct Gadget *)ctx->rubric_obj)->Width,
                  (WORD)(ctx->window->Width
                       - ctx->window->BorderLeft
                       - ctx->window->BorderRight
                       - ((struct Gadget *)ctx->rubric_obj)->LeftEdge));

    ctags[0].ti_Tag  = CHOOSER_Selected;
    ctags[0].ti_Data = (ULONG)ci;
    ctags[1].ti_Tag  = TAG_DONE;
    ctags[1].ti_Data = 0;
    SetGadgetAttrsA((struct Gadget *)ctx->channel_obj, ctx->window, 0, ctags);

    rtags[0].ti_Tag  = CHOOSER_Labels;
    rtags[0].ti_Data = (ULONG)&ctx->rubric_chooser_list;
    rtags[1].ti_Tag  = CHOOSER_Selected;
    rtags[1].ti_Data = 0;
    rtags[2].ti_Tag  = CHOOSER_Width;
    rtags[2].ti_Data = (ULONG)popup_w;
    rtags[3].ti_Tag  = TAG_DONE;
    rtags[3].ti_Data = 0;
    SetGadgetAttrsA((struct Gadget *)ctx->rubric_obj, ctx->window, 0, rtags);
}

static int gui_load_page(GuiContext *ctx, const char *channel_name, UWORD page_number)
{
    static AmittPage loaded_page;
    int result;

    result = api_load_page(ctx->api, channel_name, page_number, &loaded_page);
    if (result == AMITT_OK)
    {
        ctx->page = loaded_page;
        gui_sync_page_gadget(ctx, page_number);
        snprintf(ctx->status, sizeof(ctx->status),
                 amitt_locale_get(AMITT_MSG_STATUS_PAGE_SUMMARY),
                 ctx->channels[ctx->current_channel].display_name,
                 (ctx->current_rubric < ctx->channels[ctx->current_channel].rubric_count)
                     ? ctx->channels[ctx->current_channel].rubrics[ctx->current_rubric].name
                     : amitt_locale_get(AMITT_MSG_STATUS_UNKNOWN_RUBRIC),
                 (unsigned int)ctx->page.page_number,
                 (unsigned int)ctx->page.next_page);
        gui_refresh(ctx);
        return AMITT_OK;
    }

    snprintf(ctx->status, sizeof(ctx->status),
             amitt_locale_get(AMITT_MSG_STATUS_LOAD_ERROR),
             (unsigned int)page_number, result);
    gui_refresh(ctx);
    return result;
}

static void gui_apply_rubric(GuiContext *ctx, WORD rubric_index)
{
    AmittChannel *channel;
    UWORD page_number;

    channel = &ctx->channels[ctx->current_channel];
    ctx->current_rubric = rubric_index;
    page_number = channel->rubrics[rubric_index].page_number;
    gui_sync_page_gadget(ctx, page_number);
    gui_load_page(ctx, channel->name, page_number);
}

static UWORD gui_pick_link(const GuiContext *ctx, WORD mouse_x, WORD mouse_y)
{
    WORD column;
    WORD row;
    WORD index;

    if (mouse_x < ctx->render_left || mouse_y < ctx->render_top)
    {
        return 0;
    }

    column = (mouse_x - ctx->render_left) / ctx->cell_width;
    row = (mouse_y - ctx->render_top) / ctx->cell_height;
    if (column < 0 || column >= 39 || row < 0 || row >= 23)
    {
        return 0;
    }
    column += 1;
    /* Display starts at EP1 row 1 (row 0 is skipped), so map display row
     * back to EP1 row before comparing against link->row. */
    row += 1;

    for (index = 0; index < ctx->page.link_count; ++index)
    {
        const AmittLink *link;
        link = &ctx->page.links[index];
        if (link->row == row && column >= link->col_start && column <= link->col_end)
        {
            return link->page_number;
        }
    }

    return 0;
}

static int gui_open(GuiContext *ctx)
{
    struct Screen *pub_screen;
    struct TagItem win_tags[10];
    WORD est_border_top;
    WORD ga_top;
    WORD ga_height;
    WORD font_h;
    WORD font_w;
    WORD win_w;
    WORD win_h;

    /* --- Open libraries -------------------------------------------------- */
    printf("GUI: Opening libraries...\n"); fflush(stdout);
    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 37);
    GfxBase       = (struct GfxBase *)      OpenLibrary("graphics.library",  37);
    GadToolsBase  = (struct Library *)      OpenLibrary("gadtools.library",   37);
    DiskfontBase  = (struct Library *)      OpenLibrary("diskfont.library",   37);
    AslBase       = (struct Library *)      OpenLibrary("asl.library",        37);

    if (!IntuitionBase || !GfxBase || !DiskfontBase)
    {
        printf("GUI: ERROR - core library missing.\n"); fflush(stdout);
        return AMITT_ERR_UNAVAILABLE;
    }

    /* ReAction class libraries providing DropDown chooser and string gadgets. */
    ChooserBase = OpenLibrary("gadgets/chooser.gadget", 0);
    StringBase  = OpenLibrary("gadgets/string.gadget",  0);
    if (!ChooserBase || !StringBase)
    {
        printf("GUI: ERROR - chooser.gadget or string.gadget not available.\n"); fflush(stdout);
        return AMITT_ERR_UNAVAILABLE;
    }

    /* --- Lock public screen ---------------------------------------------- */
    pub_screen = LockPubScreen(0);
    if (!pub_screen)
    {
        printf("GUI: ERROR - LockPubScreen failed.\n"); fflush(stdout);
        return AMITT_ERR_UNAVAILABLE;
    }
    ctx->screen = pub_screen;

    /* --- Font and pens --------------------------------------------------- */
    gui_open_font(ctx);
    gui_init_teletext_pens(ctx);

    /* --- Visual info for menus ------------------------------------------- */
    printf("GUI: GetVisualInfoA...\n"); fflush(stdout);
    ctx->visual_info = GadToolsBase ? GetVisualInfoA(pub_screen, 0) : 0;

    /* --- Labels and chooser node lists ----------------------------------- */
    printf("GUI: build_channel_labels...\n"); fflush(stdout);
    gui_build_channel_labels(ctx);
    printf("GUI: build_rubric_labels...\n"); fflush(stdout);
    gui_build_rubric_labels(ctx);
    snprintf(ctx->page_string, sizeof(ctx->page_string), "%03u",
             (unsigned int)ctx->page.page_number);
    printf("GUI: build_chooser_list channels (count=%d)...\n", (int)ctx->channel_count); fflush(stdout);
    gui_build_chooser_list(&ctx->channel_chooser_list, ctx->channel_label_ptrs);
    printf("GUI: build_chooser_list rubrics (count=%d)...\n", (int)ctx->channels[ctx->current_channel].rubric_count); fflush(stdout);
    gui_build_chooser_list(&ctx->rubric_chooser_list,  ctx->rubric_label_ptrs);
    printf("GUI: chooser lists done\n"); fflush(stdout);

    /* --- Compute window dimensions --------------------------------------- */
    font_h = ctx->teletext_font ? (WORD)ctx->teletext_font->tf_YSize : 8;
    font_w = ctx->teletext_font ? (WORD)ctx->teletext_font->tf_XSize : 8;

    /*
     * Estimate BorderTop from screen metrics.
     * Actual value is read from window->BorderTop after opening and used to
     * position the gadgets precisely.
     */
    est_border_top = (WORD)(pub_screen->WBorTop + pub_screen->Font->ta_YSize + 1);
    ga_height      = 18;
    ga_top         = (WORD)(est_border_top + 3);
    ctx->gadget_row_bottom = (WORD)(ga_top + ga_height + 4);

    /*
    * Window width: sized to fit the 39 visible teletext columns exactly.
    * Source column 0 is usually a teletext control cell, so the UI renders
    * source columns 1-39 flush left.
     * Estimated borders: BorderLeft ≈ 2, BorderRight ≈ 18 (size gadget).
     * All gadget positions are computed dynamically from the actual inner
     * width after the window opens, so no fixed-pixel layout is needed.
     */
    win_w = (WORD)(font_w * 39 + 20);
    if (win_w < 260) win_w = 260;
    win_h = (WORD)(ctx->gadget_row_bottom + font_h * 23 + 24); /* 23 visible rows: skip row 0 (EP1 header) and row 24 (command) */

    /* Clamp to the visible screen area so the window fits on PAL (640×256)
     * and NTSC (640×200) without relying on WA_AutoAdjust silently cutting
     * content.  Leave at least 1 px for the public screen's title bar. */
    {
        WORD max_h = (WORD)(pub_screen->Height - pub_screen->BarHeight - 1);
        WORD max_w = pub_screen->Width;
        if (win_h > max_h) win_h = max_h;
        if (win_w > max_w) win_w = max_w;
    }

    /* --- Open Intuition window (gadgets added after) --------------------- */
    win_tags[0].ti_Tag  = WA_PubScreen;  win_tags[0].ti_Data = (ULONG)pub_screen;
    win_tags[1].ti_Tag  = WA_Title;      win_tags[1].ti_Data = (ULONG)amitt_locale_get(AMITT_MSG_APP_TITLE);
    win_tags[2].ti_Tag  = WA_Flags;      win_tags[2].ti_Data =
                              WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                              WFLG_SIZEGADGET | WFLG_SMART_REFRESH | WFLG_ACTIVATE;
    win_tags[3].ti_Tag  = WA_IDCMP;     win_tags[3].ti_Data =
                              IDCMP_CLOSEWINDOW | IDCMP_GADGETUP | IDCMP_MOUSEBUTTONS |
                              IDCMP_REFRESHWINDOW | IDCMP_VANILLAKEY | IDCMP_RAWKEY | IDCMP_MENUPICK;
    win_tags[4].ti_Tag  = WA_Left;       win_tags[4].ti_Data = 0;
    win_tags[5].ti_Tag  = WA_Top;        win_tags[5].ti_Data = 0;
    win_tags[6].ti_Tag  = WA_Width;      win_tags[6].ti_Data = (ULONG)win_w;
    win_tags[7].ti_Tag  = WA_Height;     win_tags[7].ti_Data = (ULONG)win_h;
    win_tags[8].ti_Tag  = WA_AutoAdjust; win_tags[8].ti_Data = TRUE;
    win_tags[9].ti_Tag  = TAG_DONE;      win_tags[9].ti_Data = 0;

    printf("GUI: OpenWindowTagList win_w=%d win_h=%d screen=%lx\n",
           (int)win_w, (int)win_h, (unsigned long)pub_screen);
    fflush(stdout);
    ctx->window = OpenWindowTagList(0, win_tags);
    if (!ctx->window)
    {
        printf("GUI: ERROR - OpenWindow failed.\n"); fflush(stdout);
        return AMITT_ERR_UNAVAILABLE;
    }

    /* Tighten the window width using the actual border sizes reported by the
     * opened window. The pre-open estimate is intentionally conservative and
     * often leaves spare horizontal space. */
    {
        WORD desired_w = (WORD)(ctx->window->BorderLeft + font_w * 39 + ctx->window->BorderRight);
        if (ctx->window->Width > desired_w)
            SizeWindow(ctx->window, (LONG)(desired_w - ctx->window->Width), 0);
    }

    /* Recompute gadget row using the actual window border height. */
    ga_top = (WORD)(ctx->window->BorderTop + 3);
    ctx->gadget_row_bottom = (WORD)(ga_top + ga_height + 4);

    /*
     * Page gadget: right-align against the inner right edge so it never
     * overlaps the window's right border / size gadget.
     * inner_width = Width - BorderLeft - BorderRight
     * ga_page_left = inner_width - page_width - margin(4)
     */
    {
        WORD inner_w     = (WORD)(ctx->window->Width - ctx->window->BorderLeft - ctx->window->BorderRight);
        /* Size the page number box to hold exactly 3 digits at the screen's
         * default font width plus a small pad, so it never clips on any
         * Workbench screen regardless of the chosen font size. */
        WORD sf_w        = (ctx->screen->RastPort.Font != 0)
                               ? (WORD)ctx->screen->RastPort.Font->tf_XSize
                               : 8;
        WORD page_w      = (WORD)(sf_w * 3 + 9); /* 3 digits + internal border */
        WORD btn_w       = 40;
        WORD chan_w      = (WORD)(sf_w * 8 + 32);
        WORD gap         = 2;
        WORD page_left   = (WORD)(inner_w - page_w  - gap);
        WORD next_left   = (WORD)(page_left - gap   - btn_w);
        WORD prev_left   = (WORD)(next_left - gap   - btn_w);
        WORD chan_left   = gap;
        WORD rubric_left = (WORD)(chan_left + chan_w + gap);
        WORD rubric_w    = (WORD)(prev_left - gap   - rubric_left);
        WORD channel_menu_w;
        WORD rubric_menu_w;
        if (chan_w < 96) chan_w = 96;
        if (rubric_w < 60) rubric_w = 60;
        channel_menu_w = gui_chooser_popup_width(ctx->channel_label_ptrs, sf_w,
                                                 chan_w, (WORD)(inner_w - chan_left));
        rubric_menu_w = gui_chooser_popup_width(ctx->rubric_label_ptrs, sf_w,
                                                rubric_w, (WORD)(inner_w - rubric_left));

        printf("GUI: gadget_row_bottom=%d ga_top=%d inner_w=%d page_left=%d prev_left=%d rubric_w=%d\n",
               (int)ctx->gadget_row_bottom, (int)ga_top, (int)inner_w,
               (int)page_left, (int)prev_left, (int)rubric_w);
        fflush(stdout);

        /* --- Create BOOPSI gadgets at explicit coordinates --------------- */
        ctx->channel_obj = NewObject(CHOOSER_GetClass(), NULL,
            GA_ID,            GID_CHANNEL,
            GA_RelVerify,     TRUE,
            GA_Left,          (ULONG)chan_left,
            GA_Top,           (ULONG)ga_top,
            GA_Width,         (ULONG)chan_w,
            GA_Height,        (ULONG)ga_height,
            CHOOSER_DropDown, TRUE,
            CHOOSER_Width,    (ULONG)channel_menu_w,
            CHOOSER_AutoFit,  TRUE,
            CHOOSER_Labels,   (ULONG)&ctx->channel_chooser_list,
            CHOOSER_Selected, (ULONG)ctx->current_channel,
            CHOOSER_Title,    (ULONG)amitt_locale_get(AMITT_MSG_CHANNEL_TITLE),
            TAG_DONE);

        ctx->rubric_obj = NewObject(CHOOSER_GetClass(), NULL,
            GA_ID,            GID_RUBRIC,
            GA_RelVerify,     TRUE,
            GA_Left,          (ULONG)rubric_left,
            GA_Top,           (ULONG)ga_top,
            GA_Width,         (ULONG)rubric_w,
            GA_Height,        (ULONG)ga_height,
            CHOOSER_DropDown, TRUE,
            CHOOSER_Width,    (ULONG)rubric_menu_w,
            CHOOSER_AutoFit,  TRUE,
            CHOOSER_Labels,   (ULONG)&ctx->rubric_chooser_list,
            CHOOSER_Selected, (ULONG)ctx->current_rubric,
            CHOOSER_Title,    (ULONG)amitt_locale_get(AMITT_MSG_RUBRIC_TITLE),
            TAG_DONE);

        /* Prev/Next: plain GadTools BUTTON_KIND — no extra gadget library needed. */
        if (GadToolsBase && ctx->visual_info)
        {
            struct NewGadget ng;
            struct Gadget *gad;

            gad = CreateContext(&ctx->gt_context);

            memset(&ng, 0, sizeof(ng));
            ng.ng_VisualInfo = ctx->visual_info;
            ng.ng_TextAttr   = ctx->screen->Font;
            ng.ng_Flags      = PLACETEXT_IN;

            ng.ng_LeftEdge   = prev_left;
            ng.ng_TopEdge    = ga_top;
            ng.ng_Width      = btn_w;
            ng.ng_Height     = ga_height;
            ng.ng_GadgetText = (CONST_STRPTR)amitt_locale_get(AMITT_MSG_PREV);
            ng.ng_GadgetID   = GID_PREV;
            gad = CreateGadgetA(BUTTON_KIND, gad, &ng, 0);
            ctx->gt_prev = gad;

            ng.ng_LeftEdge   = next_left;
            ng.ng_GadgetText = (CONST_STRPTR)amitt_locale_get(AMITT_MSG_NEXT);
            ng.ng_GadgetID   = GID_NEXT;
            gad = CreateGadgetA(BUTTON_KIND, gad, &ng, 0);
            ctx->gt_next = gad;
        }

        ctx->page_obj = NewObject(STRING_GetClass(), NULL,
            GA_ID,              GID_PAGE,
            GA_RelVerify,       TRUE,
            GA_Left,            (ULONG)page_left,
            GA_Top,             (ULONG)ga_top,
            GA_Width,           (ULONG)page_w,
            GA_Height,          (ULONG)ga_height,
            STRINGA_TextVal,    (ULONG)ctx->page_string,
            STRINGA_MaxChars,   5,   /* ReAction string.gadget uses 2 internally; 5 = 3 visible + NUL + 1 */
            STRINGA_MinVisible, 3,
            TAG_DONE);
    }

    if (!ctx->channel_obj || !ctx->rubric_obj || !ctx->page_obj)
    {
        printf("GUI: ERROR - gadget creation failed.\n"); fflush(stdout);
        return AMITT_ERR_UNAVAILABLE;
    }

    AddGList(ctx->window, (struct Gadget *)ctx->channel_obj, (UWORD)-1, -1, 0);
    AddGList(ctx->window, (struct Gadget *)ctx->rubric_obj,  (UWORD)-1, -1, 0);
    if (ctx->gt_context)
        AddGList(ctx->window, ctx->gt_context, (UWORD)-1, -1, 0);
    AddGList(ctx->window, (struct Gadget *)ctx->page_obj,    (UWORD)-1, -1, 0);
    RefreshGList((struct Gadget *)ctx->channel_obj, ctx->window, 0, -1);
    /* page_obj is added separately so it is not in channel_obj's chain;
     * refresh it explicitly so it renders its initial text value. */
    RefreshGList((struct Gadget *)ctx->page_obj, ctx->window, 0, 1);

    gui_set_status(ctx, amitt_locale_get(AMITT_MSG_STATUS_READY));

    /* --- GadTools menus -------------------------------------------------- */
    gui_rebuild_menus(ctx);

    printf("GUI: gui_open done.\n"); fflush(stdout);
    return AMITT_OK;
}
static void gui_close(GuiContext *ctx)
{
    struct IntuiMessage *dm;

    printf("gui_close: releasing pens\n"); fflush(stdout);
    gui_release_teletext_pens(ctx);

    /* Detach menus first. */
    if (ctx->menus && ctx->window)
        ClearMenuStrip(ctx->window);
    if (ctx->menus)
    {
        FreeMenus(ctx->menus);
        ctx->menus = 0;
    }

    /* Drain all pending messages before touching gadget objects. */
    if (ctx->window)
    {
        while ((dm = (struct IntuiMessage *)GetMsg(ctx->window->UserPort)) != 0)
            ReplyMsg((struct Message *)dm);
    }

    /* Detach chooser label lists from gadgets before freeing the nodes. */
    if (ctx->channel_obj && ctx->window)
    {
        struct TagItem t[2];
        t[0].ti_Tag = CHOOSER_Labels; t[0].ti_Data = 0;
        t[1].ti_Tag = TAG_DONE;       t[1].ti_Data = 0;
        SetGadgetAttrsA((struct Gadget *)ctx->channel_obj, ctx->window, 0, t);
    }
    if (ctx->rubric_obj && ctx->window)
    {
        struct TagItem t[2];
        t[0].ti_Tag = CHOOSER_Labels; t[0].ti_Data = 0;
        t[1].ti_Tag = TAG_DONE;       t[1].ti_Data = 0;
        SetGadgetAttrsA((struct Gadget *)ctx->rubric_obj, ctx->window, 0, t);
    }

    /* Remove gadgets from window list. */
    if (ctx->window && ctx->channel_obj)
        RemoveGList(ctx->window, (struct Gadget *)ctx->channel_obj, -1);

    /* Dispose BOOPSI gadget objects (reverse order of creation). */
    printf("gui_close: disposing gadgets\n"); fflush(stdout);
    if (ctx->page_obj)    { DisposeObject(ctx->page_obj);    ctx->page_obj    = 0; }
    if (ctx->rubric_obj)  { DisposeObject(ctx->rubric_obj);  ctx->rubric_obj  = 0; }
    if (ctx->channel_obj) { DisposeObject(ctx->channel_obj); ctx->channel_obj = 0; }

    /* Free GadTools button chain (Prev/Next).
     * RemoveGList(channel_obj, -1) above already removed the entire chain
     * (channel -> rubric -> gt_context -> prev -> next -> page), so do NOT
     * call RemoveGList again on gt_context — it is no longer in the window's
     * gadget list and re-removing it would walk stale NextGadget pointers,
     * corrupting the list and causing a privilege violation on close. */
    if (ctx->gt_context)
    {
        FreeGadgets(ctx->gt_context);
        ctx->gt_context = 0;
        ctx->gt_prev    = 0;
        ctx->gt_next    = 0;
    }

    /* Close window. */
    printf("gui_close: closing window\n"); fflush(stdout);
    if (ctx->window)
    {
        CloseWindow(ctx->window);
        ctx->window = 0;
    }

    /* Free chooser node lists now that nothing references them. */
    printf("gui_close: freeing chooser lists\n"); fflush(stdout);
    gui_free_chooser_list(&ctx->rubric_chooser_list);
    gui_free_chooser_list(&ctx->channel_chooser_list);

    if (ctx->visual_info)
    {
        FreeVisualInfo(ctx->visual_info);
        ctx->visual_info = 0;
    }

    /* Close fonts. */
    if (ctx->teletext_font)    { CloseFont(ctx->teletext_font);    ctx->teletext_font    = 0; }

    if (ctx->screen) { UnlockPubScreen(0, ctx->screen); ctx->screen = 0; }

    /* Close libraries (ReAction class libraries first). */
    printf("gui_close: closing libraries\n"); fflush(stdout);
    if (StringBase)    { CloseLibrary(StringBase);  StringBase  = 0; }
    if (ChooserBase)   { CloseLibrary(ChooserBase); ChooserBase = 0; }
    if (AslBase)       { CloseLibrary(AslBase);     AslBase     = 0; }
    if (DiskfontBase)  { CloseLibrary(DiskfontBase);DiskfontBase= 0; }
    if (GadToolsBase)  { CloseLibrary(GadToolsBase);GadToolsBase= 0; }
    if (GfxBase)       { CloseLibrary((struct Library *)GfxBase); GfxBase = 0; }
    if (IntuitionBase) { CloseLibrary((struct Library *)IntuitionBase); IntuitionBase = 0; }
    printf("gui_close: done\n"); fflush(stdout);
}

int gui_run(AmittApiContext *api, AmittChannel *channels, WORD channel_count, AmittPage *initial_page)
{
    static GuiContext ctx;
    BOOL running;
    int result;

    printf("gui_run: Initializing GUI context...\n");
    fflush(stdout);

    memset(&ctx, 0, sizeof(ctx));
    ctx.api = api;
    ctx.channels = channels;
    ctx.channel_count = channel_count;
    ctx.page = *initial_page;
    ctx.current_channel = 0;
    ctx.current_rubric = 0;

    printf("gui_run: Opening GUI...\n");
    fflush(stdout);
    result = gui_open(&ctx);
    if (result != AMITT_OK)
    {
        gui_close(&ctx);
        return result;
    }

    printf("gui_run: GUI opened successfully. Refreshing display...\n");
    fflush(stdout);

    /* Load saved bookmarks; apply the first one as default startup page. */
    bookmarks_load(ctx.bookmarks, &ctx.bookmark_count);
    printf("gui_run: Loaded %d bookmark(s).\n", (int)ctx.bookmark_count);
    fflush(stdout);
    if (ctx.bookmark_count > 0)
    {
        const char *bm_chan = ctx.bookmarks[0].channel;
        UWORD       bm_page = ctx.bookmarks[0].page;
        WORD        ci;

        printf("gui_run: Applying default bookmark: %s p.%u\n",
               bm_chan, (unsigned)bm_page);
        fflush(stdout);

        for (ci = 0; ci < ctx.channel_count; ci++)
        {
            if (strcmp(ctx.channels[ci].name, bm_chan) == 0)
            {
                gui_switch_channel(&ctx, ci);
                break;
            }
        }
        gui_sync_page_gadget(&ctx, bm_page);
        gui_load_page(&ctx, bm_chan, bm_page);
    }
    /* Rebuild menus now that bookmark slots are populated. */
    gui_rebuild_menus(&ctx);

    gui_refresh(&ctx);
    printf("gui_run: Entering event loop.\n"); fflush(stdout);
    running = TRUE;
    while (running)
    {
        struct IntuiMessage *message;

        WaitPort(ctx.window->UserPort);
        while ((message = (struct IntuiMessage *)GetMsg(ctx.window->UserPort)) != 0)
        {
            ULONG class_id  = message->Class;
            UWORD code      = message->Code;
            APTR  address   = message->IAddress;
            WORD  mouse_x   = message->MouseX;
            WORD  mouse_y   = message->MouseY;
            UWORD qualifier = message->Qualifier;
            ReplyMsg((struct Message *)message);

            if (class_id == IDCMP_CLOSEWINDOW)
            {
                running = FALSE;
            }
            else if (class_id == IDCMP_REFRESHWINDOW)
            {
                BeginRefresh(ctx.window);
                gui_refresh(&ctx);
                EndRefresh(ctx.window, TRUE);
            }
            else if (class_id == IDCMP_MOUSEBUTTONS && code == SELECTUP)
            {
                UWORD link_page = gui_pick_link(&ctx, mouse_x, mouse_y);
                if (link_page != 0)
                {
                    gui_sync_page_gadget(&ctx, link_page);
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name, link_page);
                }
            }
            else if (class_id == IDCMP_MENUPICK)
            {
                UWORD menu_code = code;
                BOOL  rebuild_menus = FALSE;
                while (menu_code != MENUNULL)
                {
                    struct MenuItem *item = ItemAddress(ctx.menus, (ULONG)menu_code);
                    /* Read NextSelect NOW before any action touches the menu strip. */
                    UWORD next_menu_code = item ? item->NextSelect : MENUNULL;
                    if (item && item->ItemFill)
                    {
                        ULONG user_data = (ULONG)GTMENUITEM_USERDATA(item);
                        if (user_data == 1) /* Open... */
                        {
                            struct FileRequester *freq;
                            if (!AslBase)
                            {
                                gui_set_status(&ctx, amitt_locale_get(AMITT_MSG_STATUS_ASL_UNAVAILABLE));
                                gui_refresh(&ctx);
                            }
                            else
                            {
                                freq = AllocAslRequest(ASL_FileRequest, 0);
                                if (freq)
                                {
                                    if (AslRequest(freq, 0))
                                    {
                                        char full_path[512];
                                        gui_compose_requester_path(full_path, sizeof(full_path),
                                                                   (const char *)freq->fr_Drawer,
                                                                   (const char *)freq->fr_File);
                                        gui_load_file(&ctx, full_path);
                                    }
                                    FreeAslRequest(freq);
                                }
                            }
                        }
                        else if (user_data == 2) /* Quit */
                        {
                            running = FALSE;
                        }
                        else if (user_data == 3) /* About... */
                        {
                            struct EasyStruct es;
                            es.es_StructSize   = sizeof(es);
                            es.es_Flags        = 0;
                            es.es_Title        = (UBYTE *)amitt_locale_get(AMITT_MSG_ABOUT_TITLE);
                            es.es_TextFormat   = (UBYTE *)amitt_locale_get(AMITT_MSG_ABOUT_TEXT);
                            es.es_GadgetFormat = (UBYTE *)amitt_locale_get(AMITT_MSG_ABOUT_OK);
                            EasyRequestArgs(ctx.window, &es, 0, 0);
                        }
                        else if (user_data == 4) /* Export Text... */
                        {
                            gui_export_text_requester(&ctx);
                        }
                        else if (user_data == 5) /* Export ILBM... */
                        {
                            gui_export_ilbm_requester(&ctx);
                        }
                        else if (user_data == 10) /* Add Bookmark */
                        {
                            /* Use the rubric name as the page title — same source as the status line. */
                            const char *bm_title = "";
                            if (ctx.current_rubric < ctx.channels[ctx.current_channel].rubric_count)
                                bm_title = ctx.channels[ctx.current_channel].rubrics[ctx.current_rubric].name;

                            if (bookmarks_add(ctx.bookmarks, &ctx.bookmark_count,
                                              ctx.channels[ctx.current_channel].name,
                                              ctx.page.page_number, bm_title))
                            {
                                bookmarks_save(ctx.bookmarks, ctx.bookmark_count);
                                rebuild_menus = TRUE;
                                gui_set_status(&ctx, amitt_locale_get(AMITT_MSG_STATUS_BM_ADDED));
                            }
                            else
                            {
                                gui_set_status(&ctx, amitt_locale_get(AMITT_MSG_STATUS_BM_FULL));
                            }
                            gui_refresh(&ctx);
                        }
                        else if (user_data == 12) /* Set as Home Page */
                        {
                            bookmarks_save_homepage(ctx.channels[ctx.current_channel].name,
                                                    ctx.page.page_number);
                            gui_set_status(&ctx, amitt_locale_get(AMITT_MSG_STATUS_HOME_SET));
                            gui_refresh(&ctx);
                        }
                        else if (user_data == 11) /* Clear All Bookmarks */
                        {
                            bookmarks_clear(ctx.bookmarks, &ctx.bookmark_count);
                            bookmarks_save(ctx.bookmarks, ctx.bookmark_count);
                            rebuild_menus = TRUE;
                            gui_set_status(&ctx, amitt_locale_get(AMITT_MSG_STATUS_READY));
                            gui_refresh(&ctx);
                        }
                        else if (user_data >= 20 &&
                                 user_data < (ULONG)(20 + AMITT_MAX_BOOKMARKS))
                        {
                            /* Load a bookmark slot. */
                            WORD slot = (WORD)(user_data - 20);
                            if (slot < ctx.bookmark_count)
                            {
                                const char *bm_chan = ctx.bookmarks[slot].channel;
                                UWORD       bm_page = ctx.bookmarks[slot].page;
                                WORD        ci;

                                /* Switch channel if needed. */
                                for (ci = 0; ci < ctx.channel_count; ci++)
                                {
                                    if (strcmp(ctx.channels[ci].name, bm_chan) == 0)
                                    {
                                        gui_switch_channel(&ctx, ci);
                                        break;
                                    }
                                }

                                gui_sync_page_gadget(&ctx, bm_page);
                                gui_load_page(&ctx, bm_chan, bm_page);
                            }
                        }
                    }
                    menu_code = next_menu_code;
                }
                /* Rebuild menus after the loop so item pointers stay valid. */
                if (rebuild_menus)
                    gui_rebuild_menus(&ctx);
            }
            else if (class_id == IDCMP_RAWKEY)
            {
                /* Raw key codes for cursor keys (qualifier 0 = no modifier). */
                if (code == 0x4F) /* cursor left — Previous page */
                {
                    UWORD cur = ctx.page.page_number;
                    UWORD prev = (cur > 100) ? (UWORD)(cur - 1) : 899;
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name, prev);
                }
                else if (code == 0x4E) /* cursor right — Next page */
                {
                    UWORD next = ctx.page.next_page;
                    if (next < 100 || next > 899) next = 100;
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name, next);
                }
            }
            else if (class_id == IDCMP_VANILLAKEY)
            {
                if (code == 13) /* Enter — load page */
                {
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name,
                                  gui_page_from_string(&ctx));
                }
            }
            else if (class_id == IDCMP_GADGETUP)
            {
                struct Gadget *gadget = (struct Gadget *)address;
                if (gadget->GadgetID == GID_CHANNEL)
                {
                    /*
                     * code = newly selected channel index (set by chooser on GADGETUP).
                     * Rebuild the rubric chooser in-place via gui_switch_channel().
                     */
                    WORD new_chan = (WORD)code;
                    if (new_chan != ctx.current_channel)
                    {
                        gui_switch_channel(&ctx, new_chan);
                        gui_apply_rubric(&ctx, 0);
                    }
                }
                else if (gadget->GadgetID == GID_RUBRIC)
                {
                    /* code = newly selected rubric index. */
                    WORD new_rub = (WORD)code;
                    if (new_rub != ctx.current_rubric)
                        gui_apply_rubric(&ctx, new_rub);
                }
                else if (gadget->GadgetID == GID_PAGE)
                {
                    /* Enter pressed in page string field. */
                    struct StringInfo *info = (struct StringInfo *)gadget->SpecialInfo;
                    if (info && info->Buffer)
                    {
                        strncpy(ctx.page_string, (char *)info->Buffer, sizeof(ctx.page_string) - 1);
                        ctx.page_string[sizeof(ctx.page_string) - 1] = '\0';
                    }
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name,
                                  gui_page_from_string(&ctx));
                }
                else if (gadget->GadgetID == GID_NEXT)
                {
                    UWORD next = ctx.page.next_page;
                    if (next < 100 || next > 899) next = 100;
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name, next);
                }
                else if (gadget->GadgetID == GID_PREV)
                {
                    UWORD cur = ctx.page.page_number;
                    UWORD prev = (cur > 100) ? (UWORD)(cur - 1) : 899;
                    gui_load_page(&ctx, ctx.channels[ctx.current_channel].name, prev);
                }
            }
        }
    }

    gui_close(&ctx);
    return AMITT_OK;
}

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
#include <string.h>

#include <dos/dos.h>
#include <proto/dos.h>

#include "bookmarks.h"

/* -------------------------------------------------------------------------
 * Internal helpers
 * ---------------------------------------------------------------------- */

/*
 * Ensure a directory exists.  CreateDir() returns a Lock on success;
 * we UnLock it immediately.  If the directory already exists CreateDir()
 * fails and we ignore the error.
 */
static void bookmarks_ensure_dir(const char *path)
{
    BPTR lock = CreateDir((STRPTR)path);
    if (lock)
        UnLock(lock);
}

/*
 * Write the bookmark list to a single path.
 * Returns 0 on success, -1 on failure.
 */
static int bookmarks_write_file(const char *path, const AmittBookmark *bm, WORD count)
{
    FILE *f;
    WORD  i;

    f = fopen(path, "w");
    if (!f)
        return -1;

    for (i = 0; i < count; i++)
        fprintf(f, "%s %u %s\n", bm[i].channel, (unsigned)bm[i].page, bm[i].title);

    fclose(f);
    return 0;
}

/* -------------------------------------------------------------------------
 * Public API
 * ---------------------------------------------------------------------- */

int bookmarks_load(AmittBookmark *bm, WORD *count)
{
    FILE *f;
    char  line[96];
    WORD  n = 0;

    *count = 0;

    f = fopen(AMITT_BOOKMARKS_ARC_PATH, "r");
    if (!f)
    {
        /* Absent file is not an error — just zero bookmarks. */
        return 0;
    }

    while (n < AMITT_MAX_BOOKMARKS && fgets(line, (int)sizeof(line), f))
    {
        char  chan[24];
        char  title[32];
        unsigned int pg = 0;

        /* Strip trailing newline. */
        {
            int len = (int)strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
                line[--len] = '\0';
        }

        title[0] = '\0';
        if (sscanf(line, "%23s %u %31[^\n]", chan, &pg, title) >= 2
                && pg >= 100 && pg <= 899)
        {
            strncpy(bm[n].channel, chan, sizeof(bm[n].channel) - 1);
            bm[n].channel[sizeof(bm[n].channel) - 1] = '\0';
            bm[n].page = (UWORD)pg;
            strncpy(bm[n].title, title, sizeof(bm[n].title) - 1);
            bm[n].title[sizeof(bm[n].title) - 1] = '\0';
            n++;
        }
    }

    fclose(f);
    *count = n;
    return 0;
}

int bookmarks_save(const AmittBookmark *bm, WORD count)
{
    /* Create parent directories silently (ignore errors if they exist). */
    bookmarks_ensure_dir(AMITT_BOOKMARKS_ENV_DIR);
    bookmarks_ensure_dir(AMITT_BOOKMARKS_ARC_DIR);

    /* Write to both ENV: (live RAM disk) and ENVARC: (persistent disk). */
    bookmarks_write_file(AMITT_BOOKMARKS_ENV_PATH, bm, count);
    return bookmarks_write_file(AMITT_BOOKMARKS_ARC_PATH, bm, count);
}

int bookmarks_add(AmittBookmark *bm, WORD *count, const char *channel, UWORD page, const char *title)
{
    WORD i;

    /* If already present, remove the duplicate first. */
    for (i = 0; i < *count; i++)
    {
        if (bm[i].page == page && strcmp(bm[i].channel, channel) == 0)
        {
            /* Shift remaining entries left. */
            WORD j;
            for (j = i; j < *count - 1; j++)
                bm[j] = bm[j + 1];
            (*count)--;
            break;
        }
    }

    if (*count >= AMITT_MAX_BOOKMARKS)
        return 0;

    strncpy(bm[*count].channel, channel, sizeof(bm[*count].channel) - 1);
    bm[*count].channel[sizeof(bm[*count].channel) - 1] = '\0';
    bm[*count].page = page;
    strncpy(bm[*count].title, title ? title : "", sizeof(bm[*count].title) - 1);
    bm[*count].title[sizeof(bm[*count].title) - 1] = '\0';
    (*count)++;
    return 1;
}

void bookmarks_clear(AmittBookmark *bm, WORD *count)
{
    (void)bm;
    *count = 0;
}

int bookmarks_load_homepage(char *channel, UWORD *page)
{
    FILE        *f;
    char         line[64];
    char         chan[24];
    unsigned int pg = 0;

    channel[0] = '\0';
    *page = 0;

    f = fopen(AMITT_HOMEPAGE_ARC_PATH, "r");
    if (!f)
        return 0; /* no home page configured */

    if (!fgets(line, (int)sizeof(line), f))
    {
        fclose(f);
        return 0;
    }
    fclose(f);

    /* Strip trailing newline. */
    {
        int len = (int)strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
    }

    if (sscanf(line, "%23s %u", chan, &pg) == 2
            && pg >= 100 && pg <= 899)
    {
        strncpy(channel, chan, 23);
        channel[23] = '\0';
        *page = (UWORD)pg;
        return 1;
    }
    return 0;
}

static int homepage_write_file(const char *path, const char *channel, UWORD page)
{
    FILE *f = fopen(path, "w");
    if (!f)
        return -1;
    fprintf(f, "%s %u\n", channel, (unsigned)page);
    fclose(f);
    return 0;
}

int bookmarks_save_homepage(const char *channel, UWORD page)
{
    bookmarks_ensure_dir(AMITT_BOOKMARKS_ENV_DIR);
    bookmarks_ensure_dir(AMITT_BOOKMARKS_ARC_DIR);
    homepage_write_file(AMITT_HOMEPAGE_ENV_PATH, channel, page);
    return homepage_write_file(AMITT_HOMEPAGE_ARC_PATH, channel, page);
}

int bookmarks_clear_homepage(void)
{
    /* Remove from both ENV: and ENVARC: — ignore errors if file absent. */
    DeleteFile((STRPTR)AMITT_HOMEPAGE_ENV_PATH);
    DeleteFile((STRPTR)AMITT_HOMEPAGE_ARC_PATH);
    return 0;
}

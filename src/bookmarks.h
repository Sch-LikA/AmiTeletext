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

#ifndef AMITT_BOOKMARKS_H
#define AMITT_BOOKMARKS_H

#include <exec/types.h>

#define AMITT_MAX_BOOKMARKS      8
#define AMITT_BOOKMARKS_ENV_DIR  "ENV:AmiTeletext"
#define AMITT_BOOKMARKS_ENV_PATH "ENV:AmiTeletext/bookmarks.prefs"
#define AMITT_BOOKMARKS_ARC_DIR  "ENVARC:AmiTeletext"
#define AMITT_BOOKMARKS_ARC_PATH "ENVARC:AmiTeletext/bookmarks.prefs"
#define AMITT_HOMEPAGE_ENV_PATH  "ENV:AmiTeletext/homepage.prefs"
#define AMITT_HOMEPAGE_ARC_PATH  "ENVARC:AmiTeletext/homepage.prefs"

/*
 * One saved channel+page pair.
 */
typedef struct AmittBookmark
{
    char  channel[24];
    UWORD page;
    char  title[32];
} AmittBookmark;

/*
 * Load bookmarks from ENVARC:AmiTeletext/bookmarks.prefs into bm[].
 * Sets *count to the number of entries read (0 .. AMITT_MAX_BOOKMARKS).
 * Returns 0 on success (even if the file is absent), -1 on read error.
 */
int bookmarks_load(AmittBookmark *bm, WORD *count);

/*
 * Save bookmarks to both ENV: and ENVARC: paths.
 * Creates the AmiTeletext sub-directory if it does not yet exist.
 * Returns 0 on success, -1 on write error.
 */
int bookmarks_save(const AmittBookmark *bm, WORD count);

/*
 * Append a channel+page pair to bm[], capping at AMITT_MAX_BOOKMARKS.
 * If the same channel+page already exists it is moved to the last slot.
 * Returns 1 if a new entry was added, 0 if the list was already full
 * and no existing match was found.
 */
int bookmarks_add(AmittBookmark *bm, WORD *count, const char *channel, UWORD page, const char *title);

/*
 * Remove all entries.
 */
void bookmarks_clear(AmittBookmark *bm, WORD *count);

/*
 * Load the startup home page from ENVARC:AmiTeletext/homepage.prefs.
 * Fills channel (up to 24 chars) and *page.
 * Returns 1 if a home page is configured, 0 if none, -1 on read error.
 */
int bookmarks_load_homepage(char *channel, UWORD *page);

/*
 * Save a channel+page pair as the startup home page.
 * Writes to both ENV: and ENVARC: paths.
 * Returns 0 on success, -1 on write error.
 */
int bookmarks_save_homepage(const char *channel, UWORD page);

/*
 * Remove the startup home page setting.
 * Returns 0 on success (including when no file existed), -1 on error.
 */
int bookmarks_clear_homepage(void);

#endif /* AMITT_BOOKMARKS_H */

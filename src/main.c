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

#include <proto/exec.h>

#include "amiteletext.h"
#include "amitt_locale.h"
#include "bookmarks.h"

/*
 * Request a 128 KB stack for the main process.  libnix reads this symbol at
 * startup and allocates a fresh stack of at least this size before calling
 * main().  The default shell stack (4-8 KB) is too small for the combined
 * depth of gui_run + GadTools/Intuition/ASL calls + local buffers.
 */
long __stack = 131072L;

static void app_init_api(AmittApiContext *api)
{
    memset(api, 0, sizeof(*api));
    api->use_fixture_channels = FALSE;
    api->use_fixture_pages = FALSE;
    strncpy(api->base_url, "https://api.teletext.ch", sizeof(api->base_url) - 1);
    strncpy(api->channels_fixture, "PROGDIR:channels_live.json", sizeof(api->channels_fixture) - 1);
    strncpy(api->page_fixture_dir, "PROGDIR:pages", sizeof(api->page_fixture_dir) - 1);
}

static void app_init_fallback_channels(AmittChannel *channels, WORD *channel_count)
{
    memset(channels, 0, sizeof(AmittChannel) * AMITT_MAX_CHANNELS);

    strncpy(channels[0].name, "welcome", sizeof(channels[0].name) - 1);
    strncpy(channels[0].display_name, amitt_locale_get(AMITT_MSG_FALLBACK_CHANNEL_DISPLAY),
            sizeof(channels[0].display_name) - 1);
    strncpy(channels[0].language, "en", sizeof(channels[0].language) - 1);
    channels[0].rubric_count = 1;
    strncpy(channels[0].rubrics[0].name, amitt_locale_get(AMITT_MSG_FALLBACK_RUBRIC_NAME),
            sizeof(channels[0].rubrics[0].name) - 1);
    channels[0].rubrics[0].page_number = 100;

    *channel_count = 1;
}

static void app_init_emergency_page(AmittPage *page)
{
    int row;
    int col;
    const char *lines[] = {
        amitt_locale_get(AMITT_MSG_EMERG_LINE_0),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_1),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_2),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_3),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_4),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_5),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_6),
        amitt_locale_get(AMITT_MSG_EMERG_LINE_7)
    };

    memset(page, 0, sizeof(*page));
    strncpy(page->channel_name, "WELCOME", sizeof(page->channel_name) - 1);
    page->page_number = 100;
    page->next_page = 100;

    for (row = 0; row < 25; ++row)
    {
        for (col = 0; col < 40; ++col)
        {
            page->rows[row][col] = ' ';
        }
    }

    page->rows[1][0] = 3;
    for (col = 0; lines[0][col] != '\0' && col < 39; ++col)
    {
        page->rows[1][col + 1] = (UBYTE)lines[0][col];
    }

    page->rows[3][0] = 7;
    for (row = 1; row < 8; ++row)
    {
        const char *text = lines[row];
        int source_col = 0;
        int target_row = row + 2;
        int target_col = 1;

        while (text[source_col] != '\0' && target_row < 25)
        {
            if (text[source_col] == '\n')
            {
                ++target_row;
                target_col = 1;
            }
            else if (target_col < 39)
            {
                page->rows[target_row][target_col++] = (UBYTE)text[source_col];
            }
            else
            {
                while (text[source_col] != '\0' && text[source_col] != '\n')
                    ++source_col;
                continue;
            }

            ++source_col;
        }
    }

    ep1_prepare_page(page);
}

int main(int argc, char **argv)
{
    AmittApiContext api;
    static AmittChannel channels[AMITT_MAX_CHANNELS];
    static AmittPage initial_page;
    WORD channel_count;
    int result;
    struct Task *me;
    ULONG stacksize;

    /*
     * Workbench launch detection.
     *
     * On Amiga C runtimes, Workbench startup is exposed to main() as
     * argc == 0, with argv carrying the WBStartup pointer internally.
     * The runtime owns the startup message and replies to Workbench on exit.
     * Do not call GetMsg()/ReplyMsg() here.
     *
     * stdout/stderr are not connected when launched from Workbench, so open
     * an AUTO-closing console window for diagnostic output.
     */
    (void)argv;
    if (argc == 0)
    {
        freopen("CON:0/0/640/100/AmiTeletext/CLOSE/AUTO", "a", stdout);
        freopen("CON:0/0/640/100/AmiTeletext/CLOSE/AUTO", "a", stderr);
    }

    /*
     * AmiSSL needs at least 64 KB of stack.  libnix honours __stack and
     * allocates a fresh stack before calling main(), so this check should
     * always pass.  It is kept as a safety net for Workbench launches where
     * the .info Stack field was not set.
     */
    me = FindTask(NULL);
    stacksize = (ULONG)me->tc_SPUpper - (ULONG)me->tc_SPLower;
    if (stacksize < 65536)
    {
        printf("ERROR: Stack too small (%u bytes).\n", (unsigned int)stacksize);
        printf("AmiSSL requires at least 65536 bytes.\n");
        printf("From CLI:       Stack 65536\n");
        printf("From Workbench: set Stack to 65536 in the icon's Information window.\n");
        return 20;
    }

    printf("AmiTeletext: Starting up...\n");
    printf("AmiTeletext: Build marker 2026-04-29-r20\n");
    fflush(stdout);

    amitt_locale_open();
    printf("AmiTeletext: Locale language='%s' catalog=%s\n",
           amitt_locale_language_code(),
           amitt_locale_catalog_loaded() ? "loaded" : "not loaded (using built-in strings)");
    fflush(stdout);

    app_init_api(&api);
    printf("AmiTeletext: API context initialized. base_url=%s\n", api.base_url);
    fflush(stdout);

    result = api_load_channels(&api, channels, &channel_count);
    if (result != AMITT_OK)
    {
        printf("AmiTeletext: ERROR loading channels (code %d)\n", result);
        fflush(stdout);
        puts("Unable to load channels fixture or API response; using fallback channel list.");
        app_init_fallback_channels(channels, &channel_count);
    }

    printf("AmiTeletext: Loaded %d channels.\n", (int)channel_count);
    fflush(stdout);

    /*
     * Load the initial page.  Priority order:
     *  1. Saved home page (ENVARC:AmiTeletext/homepage.prefs)
     *  2. Language-specific welcome fixture (e.g. pages/welcome_fr_100.json)
     *  3. Generic welcome fixture (pages/welcome_100.json)
     *  4. First real channel page 100
     *  5. Built-in emergency page
     */
    printf("AmiTeletext: Loading initial page...\n");
    fflush(stdout);

    result = AMITT_ERR_IO; /* sentinel: not yet loaded */

    {
        char home_channel[24];
        UWORD home_page = 0;

        if (bookmarks_load_homepage(home_channel, &home_page) == 1)
        {
            printf("AmiTeletext: Home page configured: channel=%s page=%u\n",
                   home_channel, (unsigned)home_page);
            fflush(stdout);
            result = api_load_page(&api, home_channel, home_page, &initial_page);
            if (result != AMITT_OK)
            {
                printf("AmiTeletext: Home page load failed (code %d), falling back.\n", result);
                fflush(stdout);
            }
        }
    }

    if (result != AMITT_OK)
    {
        char welcome_channel[24] = "welcome";
        const char *preferred_language = amitt_locale_language_code();

        if (preferred_language[0] != '\0' && strcmp(preferred_language, "en") != 0)
        {
            snprintf(welcome_channel, sizeof(welcome_channel), "welcome_%s",
                     preferred_language);
        }
        printf("AmiTeletext: Trying welcome fixture for '%s'...\n", welcome_channel);
        fflush(stdout);
        result = api_load_page(&api, welcome_channel, 100, &initial_page);
        if (result != AMITT_OK && strcmp(welcome_channel, "welcome") != 0)
        {
            printf("AmiTeletext: Language welcome not found, trying generic...\n");
            fflush(stdout);
            result = api_load_page(&api, "welcome", 100, &initial_page);
        }
    }
    if (result != AMITT_OK)
    {
        printf("AmiTeletext: Welcome page not available (code %d), using fallback.\n", result);
        fflush(stdout);
        result = api_load_page(&api, channels[0].name, 100, &initial_page);
        if (result != AMITT_OK)
        {
            printf("AmiTeletext: ERROR loading initial page (code %d)\n", result);
            fflush(stdout);
            puts("Unable to load initial teletext page; using built-in emergency page.");
            app_init_emergency_page(&initial_page);
        }
    }
    printf("AmiTeletext: Page loaded: channel=%s, page=%u\n", initial_page.channel_name, (unsigned int)initial_page.page_number);
    fflush(stdout);

    printf("AmiTeletext: Starting GUI...\n");
    fflush(stdout);
    result = gui_run(&api, channels, channel_count, &initial_page);
    printf("AmiTeletext: GUI exited with code %d.\n", result);
    fflush(stdout); /* flush before closing libraries */

    api_close(); /* close AmiSSL + bsdsocket */
    amitt_locale_close();

    return (result == AMITT_OK) ? 0 : 20;
}
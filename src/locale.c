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

#include <libraries/locale.h>

#include <proto/exec.h>
#include <proto/locale.h>

#include "amitt_locale.h"

struct LocaleBase *LocaleBase = 0;

static struct Locale *amitt_locale = 0;
static struct Catalog *amitt_catalog = 0;

static const char *amitt_default_strings[AMITT_MSG_COUNT] = {
    "AmiTeletext",
    "Channel",
    "Rubric",
    "Prev",
    "Next",
    "Ready. Use File menu or Ctrl+O to load a file.",
    "No window to export.",
    "Not enough memory for ILBM export.",
    "Cannot create ILBM file.",
    "Page exported as ILBM.",
    "Cannot create export file.",
    "Page exported as text.",
    "asl.library not available.",
    "Export Page as Text",
    "Export Page as ILBM",
    "Cannot open file.",
    "File is empty.",
    "Page loaded from file.",
    "Failed to parse page JSON format.",
    "?",
    "%s | %s | P%03u \273 P%03u",
    "Error loading P%03u (code %d)",
    "File",
    "Open...",
    "Export Text...",
    "Export ILBM...",
    "Quit",
    "Help",
    "About...",
    "About AmiTeletext",
    "AmiTeletext\nTeletext browser for AmigaOS 3.x\n\nUses AmiSSL for HTTPS and the\nteletext.ch public API (EP1 format).\n\nBuild: 2026",
    "OK",
    "asl.library not available; Ctrl+O disabled.",
    "Welcome",
    "Start page",
    "WELCOME TO AMITELETEXT",
    "",
    "No page fixture was found.",
    "",
    "You can still browse local files:",
    "Press Ctrl+O to load an EP1 JSON page.",
    "",
    "Expected files are in PROGDIR:\n  channels_live.json\n  pages/welcome_100.json",
    /* Bookmark menu strings */
    "Bookmarks",
    "Add Bookmark",
    "Clear All Bookmarks",
    "Set as Home Page",
    "Bookmark added.",
    "Bookmark list full.",
    "Home page saved."
};

static BOOL amitt_starts_with_ignore_case(const char *text, const char *prefix)
{
    while (*prefix != '\0')
    {
        char left = *text++;
        char right = *prefix++;

        if (left >= 'A' && left <= 'Z')
            left = (char)(left - 'A' + 'a');
        if (right >= 'A' && right <= 'Z')
            right = (char)(right - 'A' + 'a');
        if (left != right)
            return FALSE;
    }

    return TRUE;
}

static const char *amitt_language_from_name(const char *name)
{
    if (name == 0 || name[0] == '\0')
        return "en";
    if (amitt_starts_with_ignore_case(name, "fr") ||
        amitt_starts_with_ignore_case(name, "franc"))
        return "fr";
    if (amitt_starts_with_ignore_case(name, "de") ||
        amitt_starts_with_ignore_case(name, "deut") ||
        amitt_starts_with_ignore_case(name, "german"))
        return "de";
    if (amitt_starts_with_ignore_case(name, "it") ||
        amitt_starts_with_ignore_case(name, "ital"))
        return "it";
    return "en";
}

void amitt_locale_open(void)
{
    struct TagItem tags[3];

    if (LocaleBase != 0)
        return;

    LocaleBase = (struct LocaleBase *)(struct Library *)OpenLibrary("locale.library", 37);
    if (LocaleBase == 0)
        return;

    amitt_locale = OpenLocale(NULL);

    tags[0].ti_Tag = OC_BuiltInLanguage;
    tags[0].ti_Data = (ULONG)"english";
    tags[1].ti_Tag = OC_Version;
    tags[1].ti_Data = 1;
    tags[2].ti_Tag = TAG_DONE;
    tags[2].ti_Data = 0;

    amitt_catalog = (struct Catalog *)OpenCatalogA(amitt_locale, "AmiTeletext.catalog", tags);
}

void amitt_locale_close(void)
{
    if (amitt_catalog != 0)
    {
        CloseCatalog(amitt_catalog);
        amitt_catalog = 0;
    }
    if (amitt_locale != 0)
    {
        CloseLocale(amitt_locale);
        amitt_locale = 0;
    }
    if (LocaleBase != 0)
    {
        CloseLibrary((struct Library *)LocaleBase);
        LocaleBase = 0;
    }
}

int amitt_locale_catalog_loaded(void)
{
    return amitt_catalog != 0;
}

const char *amitt_locale_get(LONG id)
{
    if (id < 0 || id >= AMITT_MSG_COUNT)
        return "";

    if (amitt_catalog != 0)
        return (const char *)GetCatalogStr(amitt_catalog, id,
                           (CONST_STRPTR)amitt_default_strings[id]);

    return amitt_default_strings[id];
}

const char *amitt_locale_language_code(void)
{
    if (amitt_locale != 0)
    {
        const char *code;

        code = amitt_language_from_name((const char *)amitt_locale->loc_PrefLanguages[0]);
        if (strcmp(code, "en") != 0)
            return code;

        code = amitt_language_from_name((const char *)amitt_locale->loc_LanguageName);
        if (strcmp(code, "en") != 0)
            return code;
    }

    return "en";
}
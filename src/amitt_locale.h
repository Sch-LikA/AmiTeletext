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

#ifndef AMITT_LOCALE_H
#define AMITT_LOCALE_H

#include <exec/types.h>

enum
{
    AMITT_MSG_APP_TITLE = 0,
    AMITT_MSG_CHANNEL_TITLE,
    AMITT_MSG_RUBRIC_TITLE,
    AMITT_MSG_PREV,
    AMITT_MSG_NEXT,
    AMITT_MSG_STATUS_READY,
    AMITT_MSG_STATUS_NO_WINDOW_EXPORT,
    AMITT_MSG_STATUS_NO_MEMORY_ILBM,
    AMITT_MSG_STATUS_CANNOT_CREATE_ILBM,
    AMITT_MSG_STATUS_EXPORTED_ILBM,
    AMITT_MSG_STATUS_CANNOT_CREATE_TEXT,
    AMITT_MSG_STATUS_EXPORTED_TEXT,
    AMITT_MSG_STATUS_ASL_UNAVAILABLE,
    AMITT_MSG_EXPORT_TEXT_TITLE,
    AMITT_MSG_EXPORT_ILBM_TITLE,
    AMITT_MSG_STATUS_CANNOT_OPEN_FILE,
    AMITT_MSG_STATUS_FILE_EMPTY,
    AMITT_MSG_STATUS_LOADED_FILE,
    AMITT_MSG_STATUS_PARSE_FAILED,
    AMITT_MSG_STATUS_UNKNOWN_RUBRIC,
    AMITT_MSG_STATUS_PAGE_SUMMARY,
    AMITT_MSG_STATUS_LOAD_ERROR,
    AMITT_MSG_MENU_FILE,
    AMITT_MSG_MENU_OPEN,
    AMITT_MSG_MENU_EXPORT_TEXT,
    AMITT_MSG_MENU_EXPORT_ILBM,
    AMITT_MSG_MENU_QUIT,
    AMITT_MSG_MENU_HELP,
    AMITT_MSG_MENU_ABOUT,
    AMITT_MSG_ABOUT_TITLE,
    AMITT_MSG_ABOUT_TEXT,
    AMITT_MSG_ABOUT_OK,
    AMITT_MSG_STATUS_CTRL_O_DISABLED,
    AMITT_MSG_FALLBACK_CHANNEL_DISPLAY,
    AMITT_MSG_FALLBACK_RUBRIC_NAME,
    AMITT_MSG_EMERG_LINE_0,
    AMITT_MSG_EMERG_LINE_1,
    AMITT_MSG_EMERG_LINE_2,
    AMITT_MSG_EMERG_LINE_3,
    AMITT_MSG_EMERG_LINE_4,
    AMITT_MSG_EMERG_LINE_5,
    AMITT_MSG_EMERG_LINE_6,
    AMITT_MSG_EMERG_LINE_7,
    AMITT_MSG_MENU_BOOKMARKS,
    AMITT_MSG_MENU_BM_ADD,
    AMITT_MSG_MENU_BM_CLEAR,
    AMITT_MSG_MENU_BM_SET_HOME,
    AMITT_MSG_STATUS_BM_ADDED,
    AMITT_MSG_STATUS_BM_FULL,
    AMITT_MSG_STATUS_HOME_SET,
    AMITT_MSG_COUNT
};

void amitt_locale_open(void);
void amitt_locale_close(void);
const char *amitt_locale_get(LONG id);
const char *amitt_locale_language_code(void);
int amitt_locale_catalog_loaded(void);

#endif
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

#ifndef AMITELETEXT_H
#define AMITELETEXT_H

#include <exec/types.h>

#define AMITT_MAX_CHANNELS 16
#define AMITT_MAX_RUBRICS 96
#define AMITT_MAX_LABEL 96
#define AMITT_MAX_LINKS 128
#define AMITT_JSON_BUFFER 32768

enum
{
    AMITT_OK = 0,
    AMITT_ERR_IO = -1,
    AMITT_ERR_JSON = -2,
    AMITT_ERR_RANGE = -3,
    AMITT_ERR_DECODE = -4,
    AMITT_ERR_TLS_REQUIRED = -5,
    AMITT_ERR_UNAVAILABLE = -6
};

enum
{
    AMITT_CELL_TEXT = 0,
    AMITT_CELL_MOSAIC = 1
};

struct JsonToken;

typedef struct AmittRubric
{
    char name[AMITT_MAX_LABEL];
    UWORD page_number;
} AmittRubric;

typedef struct AmittChannel
{
    char name[24];
    char display_name[48];
    char language[8];
    WORD rubric_count;
    AmittRubric rubrics[AMITT_MAX_RUBRICS];
} AmittChannel;

typedef struct AmittCell
{
    UBYTE fg;
    UBYTE bg;
    UBYTE kind;
    UBYTE ch;
    UBYTE mosaic_bits;
} AmittCell;

typedef struct AmittLink
{
    UBYTE row;
    UBYTE col_start;
    UBYTE col_end;
    UWORD page_number;
} AmittLink;

typedef struct AmittPage
{
    char channel_name[24];
    UWORD page_number;
    UWORD next_page;
    UBYTE language_code;  /* EP1 languageCode; drives NOC substitution */
    UBYTE rows[25][40];
    AmittCell cells[25][40];
    WORD link_count;
    AmittLink links[AMITT_MAX_LINKS];
} AmittPage;

typedef struct AmittApiContext
{
    BOOL use_fixture_channels;
    BOOL use_fixture_pages;
    char base_url[128];
    char channels_fixture[256];
    char page_fixture_dir[256];
} AmittApiContext;

typedef struct JsonToken
{
    int type;
    int start;
    int end;
    int size;
    int parent;
} JsonToken;

int json_tokenize(const char *json, int length, JsonToken *tokens, int max_tokens);
int json_token_span(const JsonToken *tokens, int index);
int json_object_get(const char *json, const JsonToken *tokens, int object_index, const char *key);
int json_array_get(const JsonToken *tokens, int array_index, int element_index);
BOOL json_token_equals(const char *json, const JsonToken *token, const char *value);
LONG json_token_to_long(const char *json, const JsonToken *token, LONG default_value);
void json_token_to_cstr(const char *json, const JsonToken *token, char *out, ULONG out_size);

int api_load_channels(AmittApiContext *api, AmittChannel *channels, WORD *channel_count);
int api_load_page(AmittApiContext *api, const char *channel_name, UWORD page_number, AmittPage *page);
int api_parse_page_json(const char *json, AmittPage *page);
void api_close(void);

int ep1_decode_page(const char *header_b64, const char *content_b64, const char *command_b64, AmittPage *page);
void ep1_prepare_page(AmittPage *page);

int gui_run(AmittApiContext *api, AmittChannel *channels, WORD channel_count, AmittPage *initial_page);

#endif
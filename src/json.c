/*
 * json.c — Minimal single-pass JSON tokeniser for AmigaOS 3.x.
 *
 * Design constraints:
 *   - No dynamic allocation: the caller provides a fixed-size token array.
 *   - No recursion: the parent stack is implicit in the token parent field.
 *   - Subset of JSON only: no Unicode escape sequences, no exponents.
 *     Sufficient for the teletext API responses (UTF-8 text, integers,
 *     booleans, null, nested objects and arrays).
 *
 * Token layout:
 *   After a successful json_tokenize() call, tokens[0] is always the root
 *   object/array.  Each token stores [start, end) byte offsets into the
 *   original JSON string (not NUL-terminated substrings).  The parent field
 *   indexes the enclosing container token; -1 for the root.
 *
 *   Object children come in key/value pairs: tokens[n] is the STRING key,
 *   tokens[n+1] is the value (which may itself be an object or array spanning
 *   multiple tokens).  Use json_token_span() to skip over a value subtree.
 */

#include <ctype.h>
#include <stdlib.h>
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

/* Token type codes stored in JsonToken.type. */
enum
{
    JSON_UNDEFINED = 0,
    JSON_OBJECT    = 1,
    JSON_ARRAY     = 2,
    JSON_STRING    = 3,
    JSON_PRIMITIVE = 4   /* number, true, false, null */
};

/*
 * Claim the next free slot in the token array.
 * Returns the index of the new token, or -1 if the array is full.
 */
static int json_alloc_token(JsonToken *tokens, int max_tokens, int *next)
{
    if (*next >= max_tokens)
        return -1;

    tokens[*next].type   = JSON_UNDEFINED;
    tokens[*next].start  = -1;
    tokens[*next].end    = -1;
    tokens[*next].size   = 0;
    tokens[*next].parent = -1;
    return (*next)++;
}

/*
 * Tokenise a JSON string in a single left-to-right pass.
 *
 * json        — input UTF-8 JSON text (need not be NUL-terminated).
 * length      — byte length of json.
 * tokens      — caller-supplied array for output tokens.
 * max_tokens  — capacity of tokens[].
 *
 * Returns the number of tokens produced on success, or a negative
 * AMITT_ERR_* code on failure:
 *   AMITT_ERR_JSON   — malformed JSON (unmatched bracket, unterminated string).
 *   AMITT_ERR_RANGE  — tokens[] is too small for the input.
 */
int json_tokenize(const char *json, int length, JsonToken *tokens, int max_tokens)
{
    int position;
    int next;   /* index of next free token slot */
    int parent; /* index of the innermost open container, or -1 */

    next   = 0;
    parent = -1;

    for (position = 0; position < length; ++position)
    {
        int  token_index;
        char ch;

        ch = json[position];

        /* Opening bracket — push a new container token onto the parent stack. */
        if (ch == '{' || ch == '[')
        {
            token_index = json_alloc_token(tokens, max_tokens, &next);
            if (token_index < 0)
                return AMITT_ERR_RANGE;

            tokens[token_index].type   = (ch == '{') ? JSON_OBJECT : JSON_ARRAY;
            tokens[token_index].start  = position;
            tokens[token_index].parent = parent;
            if (parent >= 0)
                tokens[parent].size++;
            parent = token_index;
            continue;
        }

        /* Closing bracket — walk up the parent chain to find the matching
         * container and record its end position. */
        if (ch == '}' || ch == ']')
        {
            token_index = parent;
            while (token_index >= 0)
            {
                if ((ch == '}' && tokens[token_index].type == JSON_OBJECT) ||
                    (ch == ']' && tokens[token_index].type == JSON_ARRAY))
                {
                    tokens[token_index].end = position + 1;
                    parent = tokens[token_index].parent;
                    break;
                }
                token_index = tokens[token_index].parent;
            }
            if (token_index < 0)
                return AMITT_ERR_JSON; /* unmatched bracket */
            continue;
        }

        /* Quoted string — scan forward for the closing '"', honouring '\"'. */
        if (ch == '"')
        {
            int start = position + 1;
            ++position;
            while (position < length)
            {
                if (json[position] == '"' && json[position - 1] != '\\')
                    break;
                ++position;
            }
            if (position >= length)
                return AMITT_ERR_JSON; /* unterminated string */

            token_index = json_alloc_token(tokens, max_tokens, &next);
            if (token_index < 0)
                return AMITT_ERR_RANGE;

            tokens[token_index].type   = JSON_STRING;
            tokens[token_index].start  = start;
            tokens[token_index].end    = position; /* points at closing '"' */
            tokens[token_index].parent = parent;
            if (parent >= 0)
                tokens[parent].size++;
            continue;
        }

        /* Structural characters and whitespace — skip. */
        if (ch == ':' || ch == ',' || isspace((unsigned char)ch))
            continue;

        /* Primitive value: number (including negative), true, false, null.
         * Scan until a delimiter is found, then back up one so the outer
         * loop's ++position lands on the delimiter next iteration. */
        if (ch == '-' || isdigit((unsigned char)ch) ||
            ch == 't' || ch == 'f' || ch == 'n')
        {
            int start = position;
            while (position < length)
            {
                ch = json[position];
                if (ch == ',' || ch == ']' || ch == '}' || isspace((unsigned char)ch))
                    break;
                ++position;
            }

            token_index = json_alloc_token(tokens, max_tokens, &next);
            if (token_index < 0)
                return AMITT_ERR_RANGE;

            tokens[token_index].type   = JSON_PRIMITIVE;
            tokens[token_index].start  = start;
            tokens[token_index].end    = position;
            tokens[token_index].parent = parent;
            if (parent >= 0)
                tokens[parent].size++;

            --position; /* reprocess the delimiter on next iteration */
            continue;
        }

        return AMITT_ERR_JSON; /* unexpected character */
    }

    /* Any unclosed container is a parse error. */
    if (parent >= 0)
        return AMITT_ERR_JSON;

    return next; /* total tokens produced */
}

/*
 * Count the total number of tokens in the subtree rooted at tokens[index],
 * including the root token itself.
 *
 * Used to skip over a value (including all its nested children) when
 * iterating the flat token array.  Example: to advance from one object key
 * to the next, do child += json_token_span(tokens, child + 1) + 1.
 */
int json_token_span(const JsonToken *tokens, int index)
{
    int span  = 1;
    int child = index + 1;

    while (tokens[child].parent == index)
    {
        int child_span = json_token_span(tokens, child);
        span  += child_span;
        child += child_span;
    }

    return span;
}

/*
 * Return TRUE if the string value of token equals value (exact byte match).
 * Works for both STRING and PRIMITIVE tokens.
 */
BOOL json_token_equals(const char *json, const JsonToken *token, const char *value)
{
    int length = (int)strlen(value);
    if (token == 0)
        return FALSE;
    if ((token->end - token->start) != length)
        return FALSE;
    return strncmp(json + token->start, value, length) == 0 ? TRUE : FALSE;
}

/*
 * Copy the string value of token into out[] as a NUL-terminated C string.
 * Truncates to out_size - 1 bytes if necessary.  out[0] = '\0' on error.
 */
void json_token_to_cstr(const char *json, const JsonToken *token, char *out, ULONG out_size)
{
    ULONG copy_length;

    if (out_size == 0)
        return;

    if (token == 0 || token->start < 0 || token->end < token->start)
    {
        out[0] = '\0';
        return;
    }

    copy_length = (ULONG)(token->end - token->start);
    if (copy_length >= out_size)
        copy_length = out_size - 1;

    memcpy(out, json + token->start, copy_length);
    out[copy_length] = '\0';
}

/*
 * Parse a PRIMITIVE token as a long integer.
 * Returns default_value if the token is NULL or not a valid number.
 */
LONG json_token_to_long(const char *json, const JsonToken *token, LONG default_value)
{
    char buffer[32];
    json_token_to_cstr(json, token, buffer, sizeof(buffer));
    if (buffer[0] == '\0')
        return default_value;
    return atol(buffer);
}

/*
 * Look up a key in a JSON object and return the index of its value token.
 *
 * object_index — index of the JSON_OBJECT token.
 * key          — key name to search for (exact match).
 *
 * Returns the token index of the value, or -1 if not found.
 *
 * Iteration: object children alternate key/value.  After each key token at
 * child, its value is at child+1 and may span multiple tokens.  Use
 * json_token_span() on the value to find the next key.
 */
int json_object_get(const char *json, const JsonToken *tokens, int object_index, const char *key)
{
    int child;

    if (tokens[object_index].type != JSON_OBJECT)
        return -1;

    child = object_index + 1;
    while (tokens[child].parent == object_index)
    {
        int value_index = child + 1;
        if (json_token_equals(json, &tokens[child], key))
            return value_index;
        child = value_index + json_token_span(tokens, value_index);
    }

    return -1;
}

/*
 * Return the token index of the element at element_index in a JSON array.
 * Returns -1 if array_index is not a JSON_ARRAY or the index is out of range.
 */
int json_array_get(const JsonToken *tokens, int array_index, int element_index)
{
    int child;
    int current;

    if (tokens[array_index].type != JSON_ARRAY)
        return -1;

    child   = array_index + 1;
    current = 0;
    while (tokens[child].parent == array_index)
    {
        if (current == element_index)
            return child;
        child += json_token_span(tokens, child);
        ++current;
    }

    return -1;
}
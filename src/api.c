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

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#ifndef AMITT_VBCC_NO_BSD
#include <proto/exec.h>
#include <proto/bsdsocket.h>

#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>

/* AmiSSL — OpenSSL-compatible TLS library for AmigaOS 3.x */
#include <proto/amisslmaster.h>
#include <proto/amissl.h>
#include <amissl/amissl.h>
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>
#endif

#include "amiteletext.h"

/*
 * Library bases required by the proto/ inline stubs.
 */
struct Library *SocketBase       = 0;
struct Library *AmiSSLMasterBase = 0;
struct Library *AmiSSLBase       = 0;
struct Library *AmiSSLExtBase    = 0; /* AmiSSL v5: second library base for OpenSSL 3.x provider/trace API */

/* Set to 1 after a successful OpenAmiSSLTags() call. */
static int g_amissl_open = 0;

/* Persistent SSL context reused across requests. */
static SSL_CTX *g_ssl_ctx = 0;

/*
 * Amiga tasks often run with a very small default stack. Keep large parse
 * buffers in static storage to avoid startup stack overflows.
 */
static char g_api_json_buffer[AMITT_JSON_BUFFER];
static JsonToken g_channel_tokens[4096];
static JsonToken g_page_tokens[2048];

static int api_read_file(const char *path, char *buffer, size_t buffer_size)
{
    FILE *handle;
    size_t read_bytes;

    printf("api_read_file: opening %s\n", path);
    fflush(stdout);

    handle = fopen(path, "rb");
    if (handle == 0)
    {
        printf("api_read_file: fopen failed\n");
        fflush(stdout);
        return AMITT_ERR_IO;
    }

    read_bytes = fread(buffer, 1, buffer_size - 1, handle);
    fclose(handle);

    printf("api_read_file: read %u bytes\n", (unsigned int)read_bytes);
    fflush(stdout);

    if (read_bytes == 0)
    {
        return AMITT_ERR_IO;
    }

    buffer[read_bytes] = '\0';
    return (int)read_bytes;
}

static void api_compose_fixture_name(char *path, size_t path_size, const char *directory, const char *channel_name, UWORD page_number)
{
    char channel_lower[24];
    int index;
    size_t dir_len;
    const char *separator;

    for (index = 0; channel_name[index] != '\0' && index < (int)(sizeof(channel_lower) - 1); ++index)
    {
        channel_lower[index] = (char)tolower((unsigned char)channel_name[index]);
    }
    channel_lower[index] = '\0';

    dir_len = strlen(directory);
    if (dir_len == 0)
    {
        separator = "";
    }
    else
    {
        char last = directory[dir_len - 1];
        separator = (last == ':' || last == '/' || last == '\\') ? "" : "/";
    }

    snprintf(path, path_size, "%s%s%s_%u.json", directory, separator, channel_lower, (unsigned int)page_number);
}

static void api_lower_channel_name(const char *input, char *output, size_t output_size)
{
    size_t index;
    for (index = 0; index + 1 < output_size && input[index] != '\0'; ++index)
    {
        output[index] = (char)tolower((unsigned char)input[index]);
    }
    output[index] = '\0';
}

static int api_open_socket_base(void)
{
#ifdef AMITT_VBCC_NO_BSD
    return AMITT_ERR_UNAVAILABLE;
#else
    if (SocketBase != 0)
    {
        return AMITT_OK;
    }

    SocketBase = (struct Library *)OpenLibrary("bsdsocket.library", 4);
    if (SocketBase == 0)
    {
        return AMITT_ERR_UNAVAILABLE;
    }

    return AMITT_OK;
#endif
}

/*
 * Open AmiSSL using the modern OpenAmiSSLTags() API (AmiSSL v5+).
 * This replaces the deprecated InitAmiSSLMaster/OpenAmiSSL/InitAmiSSL chain.
 * Safe to call multiple times — no-op after first success.
 * Returns AMITT_OK on success, AMITT_ERR_UNAVAILABLE if AmiSSL is absent.
 */
static int api_open_amissl(void)
{
#ifdef AMITT_VBCC_NO_BSD
    return AMITT_ERR_UNAVAILABLE;
#else
    int sock_result;
    ULONG seed_buf[32];
    int i;

    if (g_ssl_ctx != 0)
        return AMITT_OK;

    sock_result = api_open_socket_base();
    if (sock_result != AMITT_OK)
        return sock_result;

    /* Open amisslmaster.library if not already open. */
    if (AmiSSLMasterBase == 0)
    {
        AmiSSLMasterBase = OpenLibrary("amisslmaster.library", AMISSLMASTER_MIN_VERSION);
        if (AmiSSLMasterBase == 0)
        {
            printf("api: amisslmaster.library not found\n"); fflush(stdout);
            return AMITT_ERR_UNAVAILABLE;
        }
    }

    /* OpenAmiSSLTags() = InitAmiSSLMaster + OpenAmiSSL + InitAmiSSL in one call.
     * AmiSSL_UsesOpenSSLStructs TRUE: we use SSL_CTX, SSL, etc. directly.
     * AmiSSL_GetAmiSSLBase: receives AmiSSLBase for OS3.x inline stubs.
     * AmiSSL_ErrNoPtr / AmiSSL_SocketBase: passed to InitAmiSSL internally. */
    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, TRUE,
                       AmiSSL_GetAmiSSLBase,      (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase,   (ULONG)&AmiSSLExtBase,
                       AmiSSL_ErrNoPtr,            (ULONG)&errno,
                       AmiSSL_SocketBase,           (ULONG)SocketBase,
                       TAG_DONE) != 0)
    {
        printf("api: OpenAmiSSLTags() failed\n"); fflush(stdout);
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = 0;
        return AMITT_ERR_UNAVAILABLE;
    }
    g_amissl_open = 1;

    /* Seed the entropy pool with varied data.  AmigaOS has no /dev/random;
     * mix task pointer, loop index, and two LCG streams for better spread. */
    for (i = 0; i < 32; i++)
    {
        seed_buf[i] = ((ULONG)FindTask(0) * 1103515245UL + 12345UL)
                      ^ (ULONG)(i * 0x9e3779b9UL);
    }
    RAND_seed(seed_buf, (int)sizeof(seed_buf));

    /* Create a persistent SSL context for all requests. */
    g_ssl_ctx = SSL_CTX_new(TLS_client_method());
    if (g_ssl_ctx == 0)
    {
        printf("api: SSL_CTX_new() failed\n"); fflush(stdout);
        CloseAmiSSL();
        g_amissl_open = 0;
        AmiSSLBase    = 0;
        AmiSSLExtBase = 0;
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = 0;
        return AMITT_ERR_UNAVAILABLE;
    }

    /* Cap at TLS 1.2 — TLS 1.3 on AmiSSL v5 / OpenSSL 3.x hangs inside
     * SSL_connect on 68020 (no MMU) because the X25519 key exchange requires
     * high-quality entropy from OpenSSL's DRBG which blocks when unseeded.
     * TLS 1.2 ECDHE works reliably with our manually seeded pool. */
    SSL_CTX_set_max_proto_version(g_ssl_ctx, TLS1_2_VERSION);

    SSL_CTX_set_default_verify_paths(g_ssl_ctx);
    SSL_CTX_set_verify(g_ssl_ctx, SSL_VERIFY_PEER, 0);

    printf("api: AmiSSL initialised OK\n"); fflush(stdout);
    return AMITT_OK;
#endif
}

/*
 * Close AmiSSL cleanly.  Called from api_close() at application exit.
 * CloseAmiSSL() handles CleanupAmiSSL internally (AmiSSL_InitAmiSSL default).
 */
void api_close_amissl(void)
{
#ifndef AMITT_VBCC_NO_BSD
    if (g_ssl_ctx != 0)
    {
        SSL_CTX_free(g_ssl_ctx);
        g_ssl_ctx = 0;
    }
    if (g_amissl_open)
    {
        CloseAmiSSL(); /* also calls CleanupAmiSSL internally */
        g_amissl_open = 0;
        AmiSSLBase    = 0;
        AmiSSLExtBase = 0;
    }
    if (AmiSSLMasterBase != 0)
    {
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = 0;
    }
#endif
}

/*
 * Parse an https:// URL into host, port, and base_path components.
 * Returns AMITT_OK on success.
 */
static int api_parse_https_url(const char *base_url, char *host, size_t host_size, UWORD *port, char *base_path, size_t base_path_size)
{
    const char *cursor;
    const char *slash;
    const char *colon;
    size_t host_length;

    if (strncmp(base_url, "https://", 8) == 0)
        cursor = base_url + 8;
    else if (strncmp(base_url, "http://", 7) == 0)
        cursor = base_url + 7;
    else
        return AMITT_ERR_UNAVAILABLE;

    slash = strchr(cursor, '/');
    colon = strchr(cursor, ':');
    if (slash == 0)
        slash = base_url + strlen(base_url);
    if (colon != 0 && colon > slash)
        colon = 0;

    if (colon != 0)
    {
        host_length = (size_t)(colon - cursor);
        *port = (UWORD)atoi(colon + 1);
    }
    else
    {
        host_length = (size_t)(slash - cursor);
        *port = (strncmp(base_url, "https://", 8) == 0) ? 443 : 80;
    }

    if (host_length + 1 > host_size)
        return AMITT_ERR_RANGE;

    memcpy(host, cursor, host_length);
    host[host_length] = '\0';

    if (*slash == '\0')
        strncpy(base_path, "", base_path_size);
    else
    {
        strncpy(base_path, slash, base_path_size - 1);
        base_path[base_path_size - 1] = '\0';
    }

    return AMITT_OK;
}

/*
 * Perform an HTTPS GET using AmiSSL.
 * Returns the number of body bytes written to buffer on success,
 * or a negative AMITT_ERR_* code on failure.
 */
static int api_https_get(AmittApiContext *api, const char *endpoint_path, char *buffer, size_t buffer_size)
{
#ifdef AMITT_VBCC_NO_BSD
    (void)api; (void)endpoint_path; (void)buffer; (void)buffer_size;
    return AMITT_ERR_TLS_REQUIRED;
#else
    char host[96];
    char base_path[96];
    char request_path[160];
    char request[320];
    char *body;
    struct hostent *host_entry;
    struct sockaddr_in address;
    int socket_fd;
    int result;
    int total;
    UWORD port;
    SSL *ssl;

    result = api_parse_https_url(api->base_url, host, sizeof(host), &port, base_path, sizeof(base_path));
    if (result != AMITT_OK)
        return result;

    result = api_open_amissl();
    if (result != AMITT_OK)
        return result;

    /* Build full request path and HTTP/1.0 request line. */
    snprintf(request_path, sizeof(request_path), "%s%s", base_path, endpoint_path);
    snprintf(request, sizeof(request),
             "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: AmiTeletext/0.1\r\nConnection: close\r\n\r\n",
             request_path, host);

    /* Resolve hostname. */
    host_entry = (struct hostent *)gethostbyname(host);
    if (host_entry == 0)
    {
        printf("api_https_get: gethostbyname failed for %s\n", host); fflush(stdout);
        return AMITT_ERR_IO;
    }

    /* Open TCP socket and connect. */
    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
        return AMITT_ERR_IO;

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port   = htons(port);
    memcpy(&address.sin_addr, host_entry->h_addr, (size_t)host_entry->h_length);

    if (connect(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0)
    {
        printf("api_https_get: connect() failed\n"); fflush(stdout);
        CloseSocket(socket_fd);
        return AMITT_ERR_IO;
    }

    /* Wrap the socket in SSL using SSL_set_fd() — BIO_new_socket() uses
     * POSIX read()/write() which do not exist on AmigaOS 3.x.
     * Close order: SSL_shutdown → SSL_free → CloseSocket. */
    ssl = SSL_new(g_ssl_ctx);
    if (ssl == 0)
    {
        CloseSocket(socket_fd);
        return AMITT_ERR_IO;
    }

    SSL_set_fd(ssl, socket_fd);

    /* SNI: tell the server which hostname we are connecting to. */
    SSL_set_tlsext_host_name(ssl, host);

    /* TLS handshake. */
    if (SSL_connect(ssl) <= 0)
    {
        printf("api_https_get: SSL_connect() failed\n"); fflush(stdout);
        SSL_free(ssl);
        CloseSocket(socket_fd);
        return AMITT_ERR_IO;
    }

    printf("api_https_get: %s cipher=%s\n", host, SSL_get_cipher(ssl)); fflush(stdout);

    /* Send HTTP request over TLS. */
    if (SSL_write(ssl, request, (int)strlen(request)) <= 0)
    {
        printf("api_https_get: SSL_write failed\n"); fflush(stdout);
        SSL_free(ssl);
        CloseSocket(socket_fd);
        return AMITT_ERR_IO;
    }

    /* Read response into buffer. */
    total = 0;
    while (total + 1 < (int)buffer_size)
    {
        int got = SSL_read(ssl, buffer + total, (int)(buffer_size - (size_t)total - 1));
        if (got <= 0)
            break;
        total += got;
    }
    buffer[total] = '\0';
    printf("api_https_get: read %d bytes\n", total); fflush(stdout);

    /* Close order: SSL_shutdown → SSL_free → CloseSocket.
     * SSL_free must come before CloseSocket because it releases the BIO
     * that holds a reference to the socket fd. */
    SSL_shutdown(ssl);
    SSL_free(ssl);
    CloseSocket(socket_fd);

    /* Validate status line. */
    if (strncmp(buffer, "HTTP/1.", 7) != 0 || strstr(buffer, " 200 ") == 0)
    {
        printf("api_https_get: unexpected HTTP status\n"); fflush(stdout);
        return AMITT_ERR_IO;
    }

    /* Strip headers, return body only. */
    body = strstr(buffer, "\r\n\r\n");
    if (body == 0)
        return AMITT_ERR_JSON;
    body += 4;
    memmove(buffer, body, strlen(body) + 1);
    return (int)strlen(buffer);
#endif
}

static int api_parse_http_url(const char *base_url, char *host, size_t host_size, UWORD *port, char *base_path, size_t base_path_size)
{
    const char *cursor;
    const char *slash;
    const char *colon;
    size_t host_length;

    /*
     * The live service is HTTPS-only. This plain bsdsocket path can only
     * handle raw HTTP and is kept separate so a TLS backend can replace it.
     */
    if (strncmp(base_url, "https://", 8) == 0)
    {
        return AMITT_ERR_TLS_REQUIRED;
    }
    if (strncmp(base_url, "http://", 7) != 0)
    {
        return AMITT_ERR_UNAVAILABLE;
    }

    cursor = base_url + 7;
    slash = strchr(cursor, '/');
    colon = strchr(cursor, ':');

    if (slash == 0)
    {
        slash = base_url + strlen(base_url);
    }
    if (colon != 0 && colon > slash)
    {
        colon = 0;
    }

    if (colon != 0)
    {
        host_length = (size_t)(colon - cursor);
        *port = (UWORD)atoi(colon + 1);
    }
    else
    {
        host_length = (size_t)(slash - cursor);
        *port = 80;
    }

    if (host_length + 1 > host_size)
    {
        return AMITT_ERR_RANGE;
    }

    memcpy(host, cursor, host_length);
    host[host_length] = '\0';

    if (*slash == '\0')
    {
        strncpy(base_path, "", base_path_size);
    }
    else
    {
        strncpy(base_path, slash, base_path_size - 1);
        base_path[base_path_size - 1] = '\0';
    }

    return AMITT_OK;
}

static int api_http_get(AmittApiContext *api, const char *endpoint_path, char *buffer, size_t buffer_size)
{
#ifdef AMITT_VBCC_NO_BSD
    (void)api;
    (void)endpoint_path;
    (void)buffer;
    (void)buffer_size;
    return AMITT_ERR_TLS_REQUIRED;
#else
    char host[96];
    char base_path[96];
    char request_path[160];
    char request[256];
    struct hostent *host_entry;
    struct sockaddr_in address;
    int socket_fd;
    int result;
    int total;
    char *body;
    UWORD port;

    result = api_parse_http_url(api->base_url, host, sizeof(host), &port, base_path, sizeof(base_path));
    if (result != AMITT_OK)
    {
        return result;
    }

    result = api_open_socket_base();
    if (result != AMITT_OK)
    {
        return result;
    }

    /* Keep the request deliberately simple: one blocking HTTP/1.0 exchange. */
    snprintf(request_path, sizeof(request_path), "%s%s", base_path, endpoint_path);
    snprintf(request, sizeof(request),
             "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: AmiTeletext/0.1\r\nConnection: close\r\n\r\n",
             request_path, host);

    host_entry = (struct hostent *)gethostbyname(host);
    if (host_entry == 0)
    {
        return AMITT_ERR_IO;
    }

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        return AMITT_ERR_IO;
    }

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    memcpy(&address.sin_addr, host_entry->h_addr, host_entry->h_length);

    if (connect(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0)
    {
        CloseSocket(socket_fd);
        return AMITT_ERR_IO;
    }

    if (send(socket_fd, request, (LONG)strlen(request), 0) < 0)
    {
        CloseSocket(socket_fd);
        return AMITT_ERR_IO;
    }

    total = 0;
    while (total + 1 < (int)buffer_size)
    {
        LONG got;
        got = recv(socket_fd, buffer + total, (LONG)(buffer_size - total - 1), 0);
        if (got <= 0)
        {
            break;
        }
        total += (int)got;
    }
    buffer[total] = '\0';
    CloseSocket(socket_fd);

    if (strncmp(buffer, "HTTP/1.", 7) != 0 || strstr(buffer, " 200 ") == 0)
    {
        return AMITT_ERR_IO;
    }

    body = strstr(buffer, "\r\n\r\n");
    if (body == 0)
    {
        return AMITT_ERR_JSON;
    }
    body += 4;
    memmove(buffer, body, strlen(body) + 1);
    return (int)strlen(buffer);
#endif
}

static void api_append_rubric(AmittChannel *channel, const char *name, UWORD page_number)
{
    AmittRubric *rubric;

    if (channel->rubric_count >= AMITT_MAX_RUBRICS)
    {
        return;
    }

    rubric = &channel->rubrics[channel->rubric_count++];
    strncpy(rubric->name, name, sizeof(rubric->name) - 1);
    rubric->name[sizeof(rubric->name) - 1] = '\0';
    rubric->page_number = page_number;
}

static void api_collect_rubrics(const char *json, const JsonToken *tokens, int token_count, int array_index, const char *prefix, AmittChannel *channel)
{
    int rubric_index;
    int child_index;

    if (array_index < 0 || array_index >= token_count)
    {
        return;
    }

    child_index = array_index + 1;
    rubric_index = 0;

    while (child_index >= 0 && child_index < token_count && tokens[child_index].parent == array_index)
    {
        int name_index;
        int page_index;
        int nested_index;
        char name[AMITT_MAX_LABEL];
        char full_name[AMITT_MAX_LABEL];
        int span;

        name_index = json_object_get(json, tokens, child_index, "name");
        page_index = json_object_get(json, tokens, child_index, "pageNumber");
        nested_index = json_object_get(json, tokens, child_index, "rubrics");

        if (name_index < 0 || name_index >= token_count)
        {
            break;
        }

        json_token_to_cstr(json, &tokens[name_index], name, sizeof(name));

        /* Flatten the rubric tree into a single UI-friendly list. */
        if (prefix[0] != '\0')
        {
            snprintf(full_name, sizeof(full_name), "%s / %s", prefix, name);
        }
        else
        {
            strncpy(full_name, name, sizeof(full_name) - 1);
            full_name[sizeof(full_name) - 1] = '\0';
        }

        if (page_index >= 0 && page_index < token_count)
        {
            api_append_rubric(channel, full_name, (UWORD)json_token_to_long(json, &tokens[page_index], 100));
        }
        else
        {
            api_append_rubric(channel, full_name, 100);
        }

        if (nested_index >= 0 && nested_index < token_count)
        {
            api_collect_rubrics(json, tokens, token_count, nested_index, full_name, channel);
        }

        span = json_token_span(tokens, child_index);
        if (span <= 0)
        {
            break;
        }
        child_index += span;
        ++rubric_index;
    }
}

static int api_parse_channels_json(const char *json, AmittChannel *channels, WORD *channel_count)
{
    JsonToken *tokens;
    int token_count;
    int channel_array_index;
    int child_index;

    tokens = g_channel_tokens;

    token_count = json_tokenize(json, (int)strlen(json), tokens, 4096);
    if (token_count < 0)
    {
        return token_count;
    }

    if (tokens[0].type != 2)
    {
        return AMITT_ERR_JSON;
    }

    channel_array_index = 0;
    child_index = channel_array_index + 1;
    *channel_count = 0;

    while (child_index >= 0 && child_index < token_count && tokens[child_index].parent == channel_array_index && *channel_count < AMITT_MAX_CHANNELS)
    {
        AmittChannel *channel;
        int name_index;
        int display_name_index;
        int language_index;
        int rubrics_index;
        int span;

        channel = &channels[*channel_count];
        memset(channel, 0, sizeof(*channel));

        name_index = json_object_get(json, tokens, child_index, "name");
        display_name_index = json_object_get(json, tokens, child_index, "displayName");
        language_index = json_object_get(json, tokens, child_index, "language");
        rubrics_index = json_object_get(json, tokens, child_index, "rubrics");

        if (name_index < 0 || name_index >= token_count)
        {
            return AMITT_ERR_JSON;
        }

        json_token_to_cstr(json, &tokens[name_index], channel->name, sizeof(channel->name));
        if (display_name_index >= 0 && display_name_index < token_count)
        {
            json_token_to_cstr(json, &tokens[display_name_index], channel->display_name, sizeof(channel->display_name));
        }
        else
        {
            strncpy(channel->display_name, channel->name, sizeof(channel->display_name) - 1);
            channel->display_name[sizeof(channel->display_name) - 1] = '\0';
        }
        if (language_index >= 0 && language_index < token_count)
        {
            json_token_to_cstr(json, &tokens[language_index], channel->language, sizeof(channel->language));
        }
        else
        {
            strncpy(channel->language, "und", sizeof(channel->language) - 1);
            channel->language[sizeof(channel->language) - 1] = '\0';
        }

        if (rubrics_index >= 0 && rubrics_index < token_count)
        {
            api_collect_rubrics(json, tokens, token_count, rubrics_index, "", channel);
        }

        if (channel->rubric_count == 0)
        {
            api_append_rubric(channel, "Start page", 100);
        }

        (*channel_count)++;
        span = json_token_span(tokens, child_index);
        if (span <= 0)
        {
            return AMITT_ERR_JSON;
        }
        child_index += span;
    }

    return AMITT_OK;
}

/* After ep1_decode_page populates cells, overlay any API-supplied links.
 * The API links[] array lives at subpages[0].links[] and each element has:
 *   { "page": NNN, "row": R, "col": C, "width": W, "height": H, "text": "..." }
 * We prefer these over the 3-digit-scan fallback because they are precomputed
 * and exact.  If no links array is present we leave the fallback results. */
static void api_parse_links(const char *json, JsonToken *tokens, int token_count,
                             int subpage_index, AmittPage *page)
{
    int links_array_index;
    int element_count;
    int i;

    links_array_index = json_object_get(json, tokens, subpage_index, "links");
    if (links_array_index < 0 || links_array_index >= token_count)
    {
        return;
    }
    if (tokens[links_array_index].type != 2)
    {
        return;
    }

    element_count = tokens[links_array_index].size;
    if (element_count <= 0)
    {
        return;
    }

    page->link_count = 0;

    for (i = 0; i < element_count && page->link_count < AMITT_MAX_LINKS; ++i)
    {
        int elem_index;
        int page_index, row_index, col_index, width_index;
        WORD page_num, row_num, col_num, width_num;

        elem_index = json_array_get(tokens, links_array_index, i);
        if (elem_index < 0 || elem_index >= token_count)
        {
            continue;
        }

        page_index  = json_object_get(json, tokens, elem_index, "page");
        row_index   = json_object_get(json, tokens, elem_index, "row");
        col_index   = json_object_get(json, tokens, elem_index, "col");
        width_index = json_object_get(json, tokens, elem_index, "width");

        if (page_index < 0 || row_index < 0 || col_index < 0 || width_index < 0)
        {
            continue;
        }

        page_num  = (WORD)json_token_to_long(json, &tokens[page_index],  0);
        row_num   = (WORD)json_token_to_long(json, &tokens[row_index],   0);
        col_num   = (WORD)json_token_to_long(json, &tokens[col_index],   0);
        width_num = (WORD)json_token_to_long(json, &tokens[width_index], 3);

        if (page_num < 100 || page_num > 899 || row_num < 0 || row_num >= 25 ||
            col_num < 0 || col_num >= 40)
        {
            continue;
        }

        page->links[page->link_count].page_number = (UWORD)page_num;
        page->links[page->link_count].row         = (UBYTE)row_num;
        page->links[page->link_count].col_start   = (UBYTE)col_num;
        page->links[page->link_count].col_end     = (UBYTE)(col_num + width_num - 1);
        if (page->links[page->link_count].col_end > 39)
        {
            page->links[page->link_count].col_end = 39;
        }
        page->link_count++;
    }

    printf("api_parse_links: %d API links parsed\n", (int)page->link_count);
    fflush(stdout);
}

int api_parse_page_json(const char *json, AmittPage *page)
{
    JsonToken *tokens;
    int token_count;
    int subpages_index;
    int first_subpage_index;
    int ep1_info_index;
    int data_index;
    int format_index;
    int header_index;
    int content_index;
    int command_index;
    int channel_name_index;
    int page_number_index;
    int next_page_index;

    tokens = g_page_tokens;

    token_count = json_tokenize(json, (int)strlen(json), tokens, 2048);
    if (token_count < 0)
    {
        return token_count;
    }

    if (tokens[0].type != 1)
    {
        return AMITT_ERR_JSON;
    }

    memset(page, 0, sizeof(*page));
    channel_name_index = json_object_get(json, tokens, 0, "channel");
    page_number_index = json_object_get(json, tokens, 0, "pageNumber");
    next_page_index = json_object_get(json, tokens, 0, "nextPage");
    if (channel_name_index < 0 || channel_name_index >= token_count || page_number_index < 0 || page_number_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }
    json_token_to_cstr(json, &tokens[channel_name_index], page->channel_name, sizeof(page->channel_name));
    page->page_number = (UWORD)json_token_to_long(json, &tokens[page_number_index], 100);
    if (next_page_index >= 0 && next_page_index < token_count)
    {
        page->next_page = (UWORD)json_token_to_long(json, &tokens[next_page_index], page->page_number + 1);
    }
    else
    {
        page->next_page = page->page_number + 1;
    }

    subpages_index = json_object_get(json, tokens, 0, "subpages");
    if (subpages_index < 0 || subpages_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }
    first_subpage_index = json_array_get(tokens, subpages_index, 0);
    if (first_subpage_index < 0 || first_subpage_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }
    ep1_info_index = json_object_get(json, tokens, first_subpage_index, "ep1Info");
    if (ep1_info_index < 0 || ep1_info_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }
    data_index = json_object_get(json, tokens, ep1_info_index, "data");
    if (data_index < 0 || data_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }
    format_index = json_object_get(json, tokens, data_index, "ep1Format");
    if (format_index < 0 || format_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }
    header_index = json_object_get(json, tokens, format_index, "header");
    content_index = json_object_get(json, tokens, format_index, "content");
    command_index = json_object_get(json, tokens, format_index, "commandRow");
    if (header_index < 0 || header_index >= token_count || content_index < 0 || content_index >= token_count || command_index < 0 || command_index >= token_count)
    {
        return AMITT_ERR_JSON;
    }

    /* Parse languageCode before decoding so ep1_prepare_page can apply NOC. */
    {
        int lc_index = json_object_get(json, tokens, format_index, "languageCode");
        if (lc_index >= 0 && lc_index < token_count)
        {
            char lc_buf[8];
            json_token_to_cstr(json, &tokens[lc_index], lc_buf, sizeof(lc_buf));
            page->language_code = (UBYTE)atoi(lc_buf);
        }
        else
        {
            page->language_code = 0;
        }
    }

    {
        int result;
        result = ep1_decode_page(json + tokens[header_index].start,
                                 json + tokens[content_index].start,
                                 json + tokens[command_index].start,
                                 page);
        if (result != AMITT_OK)
        {
            return result;
        }
    }

    /* Overlay precomputed links from the API response (best effort). */
    api_parse_links(json, tokens, token_count, first_subpage_index, page);
    return AMITT_OK;
}

void api_close(void)
{
    /* Close AmiSSL before closing the socket library it depends on. */
    api_close_amissl();

#ifndef AMITT_VBCC_NO_BSD
    if (SocketBase != 0)
    {
        CloseLibrary(SocketBase);
        SocketBase = 0;
        printf("api_close: SocketBase closed.\n");
        fflush(stdout);
    }
#endif
}

int api_load_channels(AmittApiContext *api, AmittChannel *channels, WORD *channel_count)
{
    char *json;
    int result;

    json = g_api_json_buffer;
    *channel_count = 0;

    printf("api_load_channels: Loading channels...\n");
    fflush(stdout);

    if (api->use_fixture_channels)
    {
        printf("api_load_channels: Reading fixture file: %s\n", api->channels_fixture);
        fflush(stdout);
        result = api_read_file(api->channels_fixture, json, sizeof(g_api_json_buffer));
    }
    else
    {
        printf("api_load_channels: Fetching from API...\n");
        fflush(stdout);
        if (strncmp(api->base_url, "https://", 8) == 0)
            result = api_https_get(api, "/channels", json, sizeof(g_api_json_buffer));
        else
            result = api_http_get(api, "/channels", json, sizeof(g_api_json_buffer));
    }

    printf("api_load_channels: Read result = %d\n", result);
    fflush(stdout);

    if (result < 0)
    {
        printf("api_load_channels: ERROR reading data (code %d)\n", result);
        fflush(stdout);
        return result;
    }

    printf("api_load_channels: Parsing JSON...\n");
    fflush(stdout);
    result = api_parse_channels_json(json, channels, channel_count);
    printf("api_load_channels: Parse result = %d, channel_count = %d\n", result, (int)*channel_count);
    fflush(stdout);
    return result;
}

int api_load_page(AmittApiContext *api, const char *channel_name, UWORD page_number, AmittPage *page)
{
    char *json;
    char endpoint[96];
    char fixture_path[300];
    char channel_lower[24];
    int result;

    json = g_api_json_buffer;

    printf("api_load_page: Loading page %u for channel %s\n", (unsigned int)page_number, channel_name);
    fflush(stdout);

    api_lower_channel_name(channel_name, channel_lower, sizeof(channel_lower));

    result = -1;

    /*
     * The welcome channel is a local splash screen — it does not exist on the
     * live API.  Channel names starting with "welcome" (e.g. "welcome",
     * "welcome_fr", "welcome_de", "welcome_it") are all served from local
     * fixture files; fall through to the caller's emergency page if absent.
     */
    if (strncmp(channel_lower, "welcome", 7) == 0)
    {
        api_compose_fixture_name(fixture_path, sizeof(fixture_path), api->page_fixture_dir, channel_lower, page_number);
        printf("api_load_page: Trying welcome fixture: %s\n", fixture_path);
        fflush(stdout);
        result = api_read_file(fixture_path, json, sizeof(g_api_json_buffer));
    }
    else
    {
        /* All real channels: fetch directly from the live API. */
        snprintf(endpoint, sizeof(endpoint), "/channels/%s/pages/%u", channel_lower, (unsigned int)page_number);
        printf("api_load_page: Fetching from API: %s\n", endpoint);
        fflush(stdout);
        if (strncmp(api->base_url, "https://", 8) == 0)
            result = api_https_get(api, endpoint, json, sizeof(g_api_json_buffer));
        else
            result = api_http_get(api, endpoint, json, sizeof(g_api_json_buffer));
    }

    printf("api_load_page: Read result = %d\n", result);
    fflush(stdout);

    if (result < 0)
    {
        printf("api_load_page: ERROR reading data (code %d)\n", result);
        fflush(stdout);
        return result;
    }

    printf("api_load_page: Parsing page JSON...\n");
    fflush(stdout);
    result = api_parse_page_json(json, page);
    printf("api_load_page: Parse result = %d\n", result);
    fflush(stdout);
    return result;
}
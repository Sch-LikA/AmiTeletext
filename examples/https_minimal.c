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

/*
 * https_minimal.c — HTTPS GET using ixemul runtime
 *
 * Uses __attribute__((constructor/destructor)) for AmiSSL init/cleanup.
 * ixemul handles exit properly, unlike libnix which crashes after
 * AmiSSL cleanup.
 *
 * Build: m68k-amigaos-gcc -m68020 -O2 -o https_minimal https_minimal.c
 * (no -noixemul flag = uses ixemul.library)
 */

/* errno for AmiSSL */
int errno;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bsdsocket.h>
#include <proto/amisslmaster.h>
#include <proto/amissl.h>

#include <amissl/amissl.h>
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>

#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>

/* Library bases */
struct Library *SocketBase = NULL;
struct Library *AmiSSLMasterBase = NULL;
struct Library *AmiSSLBase = NULL;
struct Library *AmiSSLExtBase = NULL;

static int g_amissl_ok = 0;

/* Constructor - runs before main */
__attribute__((constructor))
static void init_amissl(void)
{
    char seed_buf[64];
    int i;
    ULONG x;

    SocketBase = OpenLibrary("bsdsocket.library", 4);
    if (!SocketBase) return;

    AmiSSLMasterBase = OpenLibrary("amisslmaster.library", AMISSLMASTER_MIN_VERSION);
    if (!AmiSSLMasterBase) return;

    if (!InitAmiSSLMaster(AMISSL_CURRENT_VERSION, TRUE)) return;

    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, TRUE,
                       AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase, (ULONG)SocketBase,
                       AmiSSL_ErrNoPtr, (ULONG)&errno,
                       TAG_DONE) != 0) return;

    /* Seed entropy */
    x = (ULONG)FindTask(NULL);
    for (i = 0; i < 64; i++) {
        x = x * 1103515245 + 12345;
        seed_buf[i] = (char)(x >> 16);
    }
    RAND_seed(seed_buf, 64);

    g_amissl_ok = 1;
}

/* Destructor - runs after main returns, before exit completes */
__attribute__((destructor))
static void do_cleanup_amissl(void)
{
    if (AmiSSLBase) {
        CloseAmiSSL();
        AmiSSLBase = NULL;
        AmiSSLExtBase = NULL;
    }
    if (AmiSSLMasterBase) {
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = NULL;
    }
    if (SocketBase) {
        CloseLibrary(SocketBase);
        SocketBase = NULL;
    }
}

static int https_get(const char *host, int port, const char *path)
{
    SSL_CTX *ctx = NULL;
    SSL *ssl = NULL;
    struct hostent *he;
    struct sockaddr_in addr;
    int fd = -1;
    int ok = 0;
    static char request[512];
    static char buffer[8192];
    int n, total;

    printf("https_get: start\n"); fflush(stdout);

    if (!g_amissl_ok) {
        printf("AmiSSL not initialized\n");
        return 0;
    }

    ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) {
        printf("SSL_CTX_new failed\n");
        return 0;
    }
    printf("https_get: SSL_CTX_new OK\n"); fflush(stdout);

    SSL_CTX_set_max_proto_version(ctx, TLS1_2_VERSION);

    printf("https_get: gethostbyname(%s)...\n", host); fflush(stdout);
    he = gethostbyname(host);
    if (!he) {
        printf("gethostbyname failed\n");
        goto cleanup;
    }
    printf("https_get: gethostbyname OK\n"); fflush(stdout);

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        printf("socket failed\n");
        goto cleanup;
    }
    printf("https_get: socket OK fd=%d\n", fd); fflush(stdout);

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    memcpy(&addr.sin_addr, he->h_addr, he->h_length);

    printf("https_get: connect(%s:%d)...\n", host, port); fflush(stdout);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        printf("connect failed\n");
        goto cleanup;
    }
    printf("https_get: connect OK\n"); fflush(stdout);

    printf("https_get: SSL_new...\n"); fflush(stdout);
    ssl = SSL_new(ctx);
    if (!ssl) {
        printf("SSL_new failed\n");
        goto cleanup;
    }
    printf("https_get: SSL_new OK\n"); fflush(stdout);

    SSL_set_fd(ssl, fd);
    SSL_set_connect_state(ssl);
    printf("https_get: SSL_connect...\n"); fflush(stdout);

    if (SSL_connect(ssl) <= 0) {
        printf("SSL_connect failed\n");
        goto cleanup;
    }

    printf("https_get: connected cipher=%s\n", SSL_get_cipher(ssl)); fflush(stdout);

    snprintf(request, sizeof(request),
             "GET %s HTTP/1.0\r\n"
             "Host: %s\r\n"
             "Connection: close\r\n"
             "\r\n", path, host);

    if (SSL_write(ssl, request, strlen(request)) <= 0) {
        printf("SSL_write failed\n");
        goto cleanup;
    }

    total = 0;
    while ((n = SSL_read(ssl, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[n] = '\0';
        printf("%s", buffer);
        total += n;
    }

    printf("\n\nReceived %d bytes\n", total);
    ok = 1;

cleanup:
    printf("https_get: cleanup start\n"); fflush(stdout);
    if (ssl) {
        printf("https_get: SSL_shutdown\n"); fflush(stdout);
        if (ok) SSL_shutdown(ssl);
        printf("https_get: SSL_free\n"); fflush(stdout);
        SSL_free(ssl);
    }
    printf("https_get: CloseSocket\n"); fflush(stdout);
    if (fd >= 0) CloseSocket(fd);
    printf("https_get: SSL_CTX_free\n"); fflush(stdout);
    if (ctx) SSL_CTX_free(ctx);
    printf("https_get: cleanup done\n"); fflush(stdout);
    return ok;
}

int main(int argc, char *argv[])
{
    int port, ok, i;

    printf("https_minimal: starting (argc=%d)\n", argc);
    for (i = 0; i < argc; i++) {
        printf("  argv[%d] = \"%s\"\n", i, argv[i] ? argv[i] : "(null)");
    }
    printf("https_minimal: SocketBase=%p AmiSSLBase=%p\n", 
           (void*)SocketBase, (void*)AmiSSLBase);
    fflush(stdout);

    if (argc < 4) {
        printf("Usage: https_minimal <host> <port> <path>\n");
        return 20;
    }

    if (!argv[1] || !argv[2] || !argv[3]) {
        printf("Error: NULL argument detected\n");
        return 20;
    }

    port = atoi(argv[2]);
    printf("https_minimal: calling https_get(%s, %d, %s)\n", 
           argv[1], port, argv[3]);
    fflush(stdout);

    ok = https_get(argv[1], port, argv[3]);

    printf("https_minimal: done ok=%d\n", ok);
    printf("https_minimal: returning from main\n");
    fflush(stdout);

    /* ixemul handles exit properly - destructor will run cleanup */
    return ok ? 0 : 20;
}

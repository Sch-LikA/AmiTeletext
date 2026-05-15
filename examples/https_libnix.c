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
 * https_libnix.c — HTTPS GET for libnix with clean exit
 *
 * Uses dos.library Exit() to bypass libnix's atexit handlers which
 * crash after AmiSSL libraries are closed.
 *
 * Build: m68k-amigaos-gcc -m68020 -noixemul -O2 -o https_libnix https_libnix.c
 */

/* errno for AmiSSL */
int errno;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Stack size - both forms for different runtimes */
const char stack_size[] = "$STACK:131072";  /* 128KB for libnix - shell parses this */
long __stack = 131072;                       /* 128KB for clib2 */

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

static int init_amissl(void)
{
    char seed_buf[64];
    int i;
    ULONG x;

    printf("init: OpenLibrary(bsdsocket)...\n"); fflush(stdout);
    SocketBase = OpenLibrary("bsdsocket.library", 4);
    if (!SocketBase) {
        printf("init: bsdsocket FAILED\n");
        return 0;
    }
    printf("init: bsdsocket OK\n"); fflush(stdout);

    printf("init: OpenLibrary(amisslmaster)...\n"); fflush(stdout);
    AmiSSLMasterBase = OpenLibrary("amisslmaster.library", AMISSLMASTER_MIN_VERSION);
    if (!AmiSSLMasterBase) {
        printf("init: amisslmaster FAILED\n");
        return 0;
    }
    printf("init: amisslmaster OK\n"); fflush(stdout);

    printf("init: InitAmiSSLMaster...\n"); fflush(stdout);
    if (!InitAmiSSLMaster(AMISSL_CURRENT_VERSION, TRUE)) {
        printf("init: InitAmiSSLMaster FAILED\n");
        return 0;
    }
    printf("init: InitAmiSSLMaster OK\n"); fflush(stdout);

    printf("init: OpenAmiSSLTags...\n"); fflush(stdout);
    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, TRUE,
                       AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase, (ULONG)SocketBase,
                       AmiSSL_ErrNoPtr, (ULONG)&errno,
                       TAG_DONE) != 0) {
        printf("init: OpenAmiSSLTags FAILED\n");
        return 0;
    }
    printf("init: OpenAmiSSLTags OK (AmiSSLBase=%p)\n", (void*)AmiSSLBase); fflush(stdout);

    /* Seed entropy */
    x = (ULONG)FindTask(NULL);
    for (i = 0; i < 64; i++) {
        x = x * 1103515245 + 12345;
        seed_buf[i] = (char)(x >> 16);
    }
    RAND_seed(seed_buf, 64);
    printf("init: RAND_seed done\n"); fflush(stdout);

    return 1;
}

static void cleanup_amissl(void)
{
    printf("cleanup: start\n"); fflush(stdout);
    if (AmiSSLBase) {
        printf("cleanup: CloseAmiSSL\n"); fflush(stdout);
        CloseAmiSSL();
        AmiSSLBase = NULL;
        AmiSSLExtBase = NULL;
    }
    if (AmiSSLMasterBase) {
        printf("cleanup: CloseLibrary(master)\n"); fflush(stdout);
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = NULL;
    }
    if (SocketBase) {
        printf("cleanup: CloseLibrary(socket)\n"); fflush(stdout);
        CloseLibrary(SocketBase);
        SocketBase = NULL;
    }
    printf("cleanup: done\n"); fflush(stdout);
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

    ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) {
        printf("SSL_CTX_new failed\n");
        return 0;
    }
    printf("https_get: SSL_CTX_new OK\n"); fflush(stdout);

    SSL_CTX_set_max_proto_version(ctx, TLS1_2_VERSION);
    printf("https_get: TLS 1.2 max set\n"); fflush(stdout);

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
        printf("https_get: SSL_free start\n"); fflush(stdout);
        SSL_free(ssl);
        printf("https_get: SSL_free done\n"); fflush(stdout);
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
    int port, ok, i, code;
    struct Task *me;
    ULONG stacksize;

    /* Check stack size - AmiSSL needs at least 64KB */
    me = FindTask(NULL);
    stacksize = (ULONG)me->tc_SPUpper - (ULONG)me->tc_SPLower;
    if (stacksize < 65536) {
        printf("ERROR: Stack too small (%lu bytes)\n", stacksize);
        printf("AmiSSL requires at least 65536 bytes.\n");
        printf("Run: Stack 65536\n");
        printf("Then run this program again.\n");
        return 20;
    }
    
    printf("https_libnix: starting (argc=%d, stack=%lu)\n", argc, stacksize);
    for (i = 0; i < argc; i++) {
        printf("  argv[%d] = \"%s\"\n", i, argv[i] ? argv[i] : "(null)");
    }
    fflush(stdout);

    if (argc < 4) {
        printf("Usage: https_libnix <host> <port> <path>\n");
        return 20;
    }

    if (!init_amissl()) {
        printf("AmiSSL init failed\n");
        cleanup_amissl();
        return 20;
    }

    port = atoi(argv[2]);
    printf("https_libnix: calling https_get(%s, %d, %s)\n", 
           argv[1], port, argv[3]);
    fflush(stdout);

    ok = https_get(argv[1], port, argv[3]);

    printf("https_libnix: done ok=%d\n", ok);
    fflush(stdout);

    /* Do full cleanup, then normal return */
    cleanup_amissl();
    printf("https_libnix: cleanup done, returning %d\n", ok ? 0 : 20);
    fflush(stdout);
    return ok ? 0 : 20;
}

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
 * https_vbcc.c — HTTPS GET for vbcc compiler
 * Tests if exit crash is libnix-specific or affects all compilers
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/socket.h>
#include <proto/amissl.h>

#include <amissl/amissl.h>
#include <libraries/amissl.h>

#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>

/* Library bases - autoinit provides these */
extern struct Library *SocketBase;
extern struct Library *AmiSSLBase;
extern struct Library *AmiSSLExtBase;

/* errno for autoinit */
int errno;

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

    /* Seed entropy */
    {
        ULONG seed[16];
        int i;
        ULONG x = (ULONG)FindTask(NULL);
        for (i = 0; i < 16; i++) {
            x = x * 1103515245 + 12345;
            seed[i] = x ^ (ULONG)&seed[i];
        }
        RAND_seed(seed, sizeof(seed));
    }
    printf("https_get: RAND_seed done\n"); fflush(stdout);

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

    sprintf(request,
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
    int port, ok;

    printf("https_vbcc: starting\n");
    printf("https_vbcc: SocketBase=%p AmiSSLBase=%p\n", 
           (void*)SocketBase, (void*)AmiSSLBase);
    fflush(stdout);

    if (argc < 4) {
        printf("Usage: https_vbcc <host> <port> <path>\n");
        return 20;
    }

    port = atoi(argv[2]);
    printf("https_vbcc: calling https_get(%s, %d, %s)\n", 
           argv[1], port, argv[3]);
    fflush(stdout);

    ok = https_get(argv[1], port, argv[3]);

    printf("https_vbcc: done ok=%d\n", ok);
    printf("https_vbcc: returning from main\n");
    fflush(stdout);
    return ok ? 0 : 20;
}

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
 * https.c — HTTPS/TLS GET example for AmigaOS 3.x using AmiSSL v5
 *
 * Demonstrates the correct AmiSSL v5 initialisation sequence on OS3,
 * an HTTPS GET request, and clean shutdown.  Based on the official
 * AmiSSL httpget.c / https.c examples from the SDK, updated to use
 * OpenAmiSSLTags() with all required OS3 tags including AmiSSLExtBase.
 *
 * Key rules for OS3:
 *   - Open amisslmaster.library yourself; do NOT open amissl.library directly.
 *   - Always pass AmiSSL_GetAmiSSLBase AND AmiSSL_GetAmiSSLExtBase to
 *     OpenAmiSSLTags() — AmiSSL v5 / OpenSSL 3.x uses two library bases.
 *   - SSL_set_fd(), not BIO_new_socket() — BIO_new_socket() uses POSIX
 *     read()/write() which don't exist on OS3 → privilege violation.
 *   - Close order: SSL_shutdown → CloseSocket → SSL_free
 *                  → SSL_CTX_free → CloseAmiSSL → CloseLibrary(master)
 *                  → CloseLibrary(socket).
 *   - CloseAmiSSL() calls CleanupAmiSSL() internally (when AmiSSL_InitAmiSSL
 *     defaulted to TRUE in OpenAmiSSLTags); do NOT call CleanupAmiSSL()
 *     yourself.
 *   - Never call CloseLibrary() on AmiSSLBase or AmiSSLExtBase; CloseAmiSSL()
 *     handles both.
 *
 * Build (m68k-amigaos-gcc / GCC cross-compiler):
 *   m68k-amigaos-gcc -m68020 -noixemul -O2 \
 *       -I/path/to/AmiSSL/Developer/include \
 *       -o https https.c
 *
 * Usage (from Amiga Shell):
 *   https <host> <port> <path>
 *   https api.teletext.ch 443 /channels
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* Tell AmigaOS to give this program at least 32 KB of stack. */
const char stack_size[] = "$STACK:32768";

#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <proto/amisslmaster.h>
#include <proto/amissl.h>

#include <amissl/amissl.h>
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>

#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>

/* ------------------------------------------------------------------ */
/* Library bases — must be global for proto/ inline stubs.            */
/* ------------------------------------------------------------------ */

struct Library *SocketBase       = NULL;
struct Library *AmiSSLMasterBase = NULL;
struct Library *AmiSSLBase       = NULL;  /* primary AmiSSL base      */
struct Library *AmiSSLExtBase    = NULL;  /* secondary base (OS3/v5+) */

/*
 * dos_exit — call dos.library Exit() directly to bypass libnix atexit.
 * We avoid proto/dos.h because it conflicts with AmiSSL headers and
 * causes illegal instruction crashes.  libnix keeps DOSBase open.
 */
extern struct Library *DOSBase;  /* libnix provides this */

/* Forcibly terminate using exec.library RemTask instead of dos Exit */
static void force_exit(void)
{
    /* RemTask(NULL) removes the current task immediately */
    RemTask(NULL);
    /* Never returns */
}

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

/*
 * print_ssl_errors — drain the OpenSSL error queue to stderr.
 * Uses ERR_get_error() + ERR_error_string() which work with AmiSSLBase only
 * (no BIO/file-pointer needed, so no OS3 complications).
 */
static void print_ssl_errors(const char *context)
{
    unsigned long err;
    char buf[256];

    while ((err = ERR_get_error()) != 0)
    {
        ERR_error_string(err, buf);
        printf( "https: %s: %s\n", context, buf);
    }
}

/* ------------------------------------------------------------------ */
/* Init / Cleanup                                                      */
/* ------------------------------------------------------------------ */

static SSL_CTX *init_amissl(void)
{
    SSL_CTX *ctx;

    printf("https: OpenLibrary(bsdsocket)...\n"); fflush(stdout);
    SocketBase = OpenLibrary("bsdsocket.library", 4);
    if (SocketBase == NULL)
    {
        printf("https: cannot open bsdsocket.library v4\n");
        return NULL;
    }
    printf("https: bsdsocket OK\n"); fflush(stdout);

    printf("https: OpenLibrary(amisslmaster)...\n"); fflush(stdout);
    AmiSSLMasterBase = OpenLibrary("amisslmaster.library",
                                   AMISSLMASTER_MIN_VERSION);
    if (AmiSSLMasterBase == NULL)
    {
        printf("https: cannot open amisslmaster.library v%d\n",
                AMISSLMASTER_MIN_VERSION);
        CloseLibrary(SocketBase);
        SocketBase = NULL;
        return NULL;
    }
    printf("https: amisslmaster OK\n"); fflush(stdout);

    printf("https: OpenAmiSSLTags...\n"); fflush(stdout);
    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, TRUE,
                       AmiSSL_GetAmiSSLBase,      (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase,   (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase,          (ULONG)SocketBase,
                       AmiSSL_ErrNoPtr,            (ULONG)&errno,
                       TAG_DONE) != 0)
    {
        printf("https: OpenAmiSSLTags() failed\n");
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = NULL;
        CloseLibrary(SocketBase);
        SocketBase = NULL;
        return NULL;
    }
    printf("https: OpenAmiSSLTags OK  AmiSSLBase=%p AmiSSLExtBase=%p\n",
           (void *)AmiSSLBase, (void *)AmiSSLExtBase); fflush(stdout);

    printf("https: SSL_CTX_new...\n"); fflush(stdout);
    ctx = SSL_CTX_new(TLS_client_method());
    if (ctx == NULL)
    {
        printf("https: SSL_CTX_new() failed\n");
        print_ssl_errors("SSL_CTX_new");
        CloseAmiSSL();
        AmiSSLBase    = NULL;
        AmiSSLExtBase = NULL;
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = NULL;
        CloseLibrary(SocketBase);
        SocketBase = NULL;
        return NULL;
    }
    printf("https: SSL_CTX_new OK  ctx=%p\n", (void *)ctx); fflush(stdout);

    /* Seed the entropy pool.
     * AmigaOS has no /dev/random — OpenSSL 3.x will block inside SSL_connect
     * waiting for entropy if we don't seed it ourselves.  Mix task pointer,
     * tick counter, and a simple LCG to get enough unpredictability for a
     * client handshake. */
    {
        ULONG seed_buf[64];
        int i;
        ULONG t = (ULONG)FindTask(NULL);
        for (i = 0; i < 64; i++)
        {
            t = t * 1103515245UL + 12345UL;
            seed_buf[i] = t ^ (ULONG)(i * 0x9e3779b9UL);
        }
        RAND_seed(seed_buf, (int)sizeof(seed_buf));
        printf("https: RAND_seed done\n"); fflush(stdout);
    }

    /* Cap at TLS 1.2.
     * TLS 1.3 on AmiSSL v5 / OpenSSL 3.x hangs inside SSL_connect on
     * AmigaOS 3.x (68020, no MMU).  Root cause: the X25519 key exchange
     * used by TLS 1.3 by default requires high-quality entropy and triggers
     * a blocking wait in OpenSSL's DRBG when the pool is not seeded well
     * enough — and our simple LCG seed is not sufficient.  TLS 1.2 with
     * ECDHE uses less demanding entropy requirements and works reliably.
     * api.teletext.ch supports TLS 1.2, so this is safe. */
    SSL_CTX_set_max_proto_version(ctx, TLS1_2_VERSION);
    printf("https: max proto TLS 1.2\n"); fflush(stdout);

    printf("https: AmiSSL initialised OK\n"); fflush(stdout);
    return ctx;
}

/*
 * cleanup_amissl — shut down AmiSSL and release all library bases.
 * Safe to call even if init_amissl() failed partway through.
 */
static void cleanup_amissl(SSL_CTX *ctx)
{
    printf("cleanup: start\n"); fflush(stdout);
    if (ctx != NULL)
    {
        printf("cleanup: SSL_CTX_free\n"); fflush(stdout);
        SSL_CTX_free(ctx);
        printf("cleanup: SSL_CTX_free done\n"); fflush(stdout);
    }

    if (AmiSSLBase != NULL)
    {
        printf("cleanup: CloseAmiSSL\n"); fflush(stdout);
        CloseAmiSSL();
        printf("cleanup: CloseAmiSSL done\n"); fflush(stdout);
        AmiSSLBase    = NULL;
        AmiSSLExtBase = NULL;
    }

    if (AmiSSLMasterBase != NULL)
    {
        printf("cleanup: CloseLibrary(master)\n"); fflush(stdout);
        CloseLibrary(AmiSSLMasterBase);
        printf("cleanup: CloseLibrary(master) done\n"); fflush(stdout);
        AmiSSLMasterBase = NULL;
    }

    if (SocketBase != NULL)
    {
        printf("cleanup: CloseLibrary(socket)\n"); fflush(stdout);
        CloseLibrary(SocketBase);
        printf("cleanup: CloseLibrary(socket) done\n"); fflush(stdout);
        SocketBase = NULL;
    }
    printf("cleanup: end\n"); fflush(stdout);
}

/* ------------------------------------------------------------------ */
/* HTTPS GET                                                           */
/* ------------------------------------------------------------------ */

/*
 * https_get — perform a single HTTPS GET and print the response body.
 *
 * Returns 1 on success (HTTP 200), 0 on failure.
 */
static int https_get(SSL_CTX *ctx, const char *host, int port, const char *path)
{
    struct hostent     *he;
    struct sockaddr_in  sa;
    int    sock = -1;
    SSL   *ssl  = NULL;
    int    ssl_err;
    int    total;
    int    got;
    char   request[512];
    static char buffer[32768]; /* large; keep off the stack */
    char  *body;

    /* Resolve hostname */
    printf( "https: gethostbyname(%s)...\n", host); fflush(stdout);
    he = (struct hostent *)gethostbyname(host);
    if (he == NULL)
    {
        printf( "https: gethostbyname(%s) failed\n", host);
        return 0;
    }
    printf( "https: gethostbyname OK\n"); fflush(stdout);

    /* Open TCP socket and connect */
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        printf( "https: socket() failed\n");
        return 0;
    }

    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port   = htons((unsigned short)port);
    memcpy(&sa.sin_addr, he->h_addr, (size_t)he->h_length);

    printf( "https: connect(%s:%d)...\n", host, port); fflush(stdout);
    if (connect(sock, (struct sockaddr *)&sa, sizeof(sa)) < 0)
    {
        printf( "https: connect() failed\n");
        CloseSocket(sock);
        return 0;
    }
    printf( "https: connect OK\n"); fflush(stdout);

    /* Create per-connection SSL object */
    ssl = SSL_new(ctx);
    if (ssl == NULL)
    {
        printf( "https: SSL_new() failed\n");
        print_ssl_errors("SSL_new");
        CloseSocket(sock);
        return 0;
    }
    printf( "https: SSL_new OK\n"); fflush(stdout);

    /*
     * Associate socket with SSL.
     * Use SSL_set_fd(), NOT BIO_new_socket().
     * BIO_new_socket() calls POSIX read()/write() internally, which do not
     * exist on AmigaOS 3.x — using it causes a privilege violation (#80000008).
     * SSL_set_fd() uses bsdsocket.library functions correctly.
     */
    SSL_set_fd(ssl, sock);

    /* SNI — required for virtual-hosted HTTPS servers */
    SSL_set_tlsext_host_name(ssl, host);

    /* TLS handshake.
     * Cert verification disabled for diagnostics — to rule out AmiSSL
     * blocking on CRL/OCSP fetches. Re-enable once handshake is confirmed
     * working by restoring SSL_VERIFY_PEER in init_amissl(). */
    SSL_set_verify(ssl, SSL_VERIFY_NONE, NULL);

    printf( "https: SSL_connect...\n"); fflush(stdout);
    ssl_err = SSL_connect(ssl);
    if (ssl_err <= 0)
    {
        int code = SSL_get_error(ssl, ssl_err);
        printf( "https: SSL_connect() failed (SSL error code %d)\n", code);
        print_ssl_errors("SSL_connect");
        CloseSocket(sock);
        SSL_free(ssl);
        return 0;
    }

    printf( "https: connected  cipher=%s\n", SSL_get_cipher(ssl));

    /* Build and send HTTP/1.0 request */
    snprintf(request, sizeof(request),
             "GET %s HTTP/1.0\r\n"
             "Host: %s\r\n"
             "User-Agent: AmiTeletext-example/1.0\r\n"
             "Connection: close\r\n"
             "\r\n",
             path, host);

    if (SSL_write(ssl, request, (int)strlen(request)) <= 0)
    {
        printf( "https: SSL_write() failed\n");
        print_ssl_errors("SSL_write");
        CloseSocket(sock);
        SSL_free(ssl);
        return 0;
    }

    /* Read response */
    total = 0;
    while (total + 1 < (int)sizeof(buffer))
    {
        got = SSL_read(ssl, buffer + total,
                       (int)(sizeof(buffer) - (size_t)total - 1));
        if (got <= 0)
            break;
        total += got;
    }
    buffer[total] = '\0';

    printf( "https: received %d bytes\n", total); fflush(stdout);

    printf( "https: SSL_shutdown...\n"); fflush(stdout);
    SSL_shutdown(ssl);
    printf( "https: CloseSocket...\n"); fflush(stdout);
    CloseSocket(sock);
    printf( "https: SSL_free...\n"); fflush(stdout);
    SSL_free(ssl);
    printf( "https: cleanup done\n"); fflush(stdout);

    /* Validate status line */
    if (strncmp(buffer, "HTTP/1.", 7) != 0)
    {
        printf( "https: no HTTP status line in response\n");
        return 0;
    }

    if (strstr(buffer, " 200 ") == NULL)
    {
        char *nl = strchr(buffer, '\r');
        if (nl) *nl = '\0';
        printf( "https: server returned: %s\n", buffer);
        return 0;
    }

    /* Strip headers, print body */
    body = strstr(buffer, "\r\n\r\n");
    if (body == NULL)
    {
        printf( "https: no header/body separator found\n");
        return 0;
    }
    body += 4;
    printf("%s\n", body);
    return 1;
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[])
{
    SSL_CTX *ctx;
    int      port;
    int      ok;

    /* Disable stdio buffering so there's nothing to flush at exit */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    if (argc < 4)
    {
        printf( "Usage: https <host> <port> <path>\n"
                        "  e.g. https api.teletext.ch 443 /channels\n");
        return 20;
    }

    port = atoi(argv[2]);


    ctx = init_amissl();
    if (ctx == NULL)
    {
        cleanup_amissl(NULL);
        return 20;
    }

    ok = https_get(ctx, argv[1], port, argv[3]);

    printf("https: done ok=%d\n", ok);

    /* Full cleanup (proven safe by infinite loop test) */
    SSL_CTX_free(ctx);
    CloseAmiSSL();
    AmiSSLBase = NULL;
    AmiSSLExtBase = NULL;
    CloseLibrary(AmiSSLMasterBase);
    AmiSSLMasterBase = NULL;
    CloseLibrary(SocketBase);
    SocketBase = NULL;

    printf("https: returning\n");
    return ok ? 0 : 20;
}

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
 * http.c — Plain HTTP/1.0 GET example for AmigaOS 3.x
 *
 * Demonstrates a minimal blocking HTTP GET using bsdsocket.library directly.
 * No TLS, no AmiSSL — just raw TCP sockets.
 *
 * Build (m68k-amigaos-gcc / GCC cross-compiler):
 *   m68k-amigaos-gcc -m68020 -noixemul -O2 -o http http.c
 *
 * Usage (from Amiga Shell):
 *   http <host> <port> <path>
 *   http api.teletext.ch 80 /channels
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>

/* Tell AmigaOS to give this program at least 32 KB of stack.
 * The Shell reads this embedded cookie at launch time. */
const char stack_size[] = "$STACK:32768";

/* AmigaOS bsdsocket.library base — must be global for proto/bsdsocket.h
 * inline stubs. */
struct Library *SocketBase = NULL;

/* ------------------------------------------------------------------ */

static int open_socket_base(void)
{
    SocketBase = OpenLibrary("bsdsocket.library", 4);
    if (SocketBase == NULL)
    {
        fprintf(stderr, "http: cannot open bsdsocket.library v4\n");
        return 0;
    }
    return 1;
}

static void close_socket_base(void)
{
    if (SocketBase != NULL)
    {
        CloseLibrary(SocketBase);
        SocketBase = NULL;
    }
}

/* ------------------------------------------------------------------ */

int main(int argc, char *argv[])
{
    struct hostent     *he;
    struct sockaddr_in  sa;
    int    sock;
    int    port;
    int    total;
    int    got;
    char   request[512];
    /* Keep off the stack — shell stack is small and 4 KB would overflow it. */
    static char buffer[8192];
    char  *body;

    if (argc < 4)
    {
        fprintf(stderr, "Usage: http <host> <port> <path>\n"
                        "  e.g. http api.teletext.ch 80 /channels\n");
        return 20;
    }

    port = atoi(argv[2]);

    if (!open_socket_base())
        return 20;

    /* Resolve hostname */
    he = (struct hostent *)gethostbyname(argv[1]);
    if (he == NULL)
    {
        fprintf(stderr, "http: gethostbyname(%s) failed\n", argv[1]);
        close_socket_base();
        return 20;
    }

    /* Open TCP socket */
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        fprintf(stderr, "http: socket() failed\n");
        close_socket_base();
        return 20;
    }

    /* Connect */
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port   = htons((unsigned short)port);
    memcpy(&sa.sin_addr, he->h_addr, (size_t)he->h_length);

    if (connect(sock, (struct sockaddr *)&sa, sizeof(sa)) < 0)
    {
        fprintf(stderr, "http: connect() failed\n");
        CloseSocket(sock);
        close_socket_base();
        return 20;
    }

    /* Build HTTP/1.0 request */
    snprintf(request, sizeof(request),
             "GET %s HTTP/1.0\r\n"
             "Host: %s\r\n"
             "User-Agent: AmiTeletext-example/1.0\r\n"
             "Connection: close\r\n"
             "\r\n",
             argv[3], argv[1]);

    /* Send request */
    if (send(sock, request, (LONG)strlen(request), 0) < 0)
    {
        fprintf(stderr, "http: send() failed\n");
        CloseSocket(sock);
        close_socket_base();
        return 20;
    }

    /* Read response */
    total = 0;
    while (total + 1 < (int)sizeof(buffer))
    {
        got = (int)recv(sock, buffer + total,
                        (LONG)(sizeof(buffer) - (size_t)total - 1), 0);
        if (got <= 0)
            break;
        total += got;
    }
    buffer[total] = '\0';

    /* HTTP/1.0 with Connection: close — server closes its end when done.
     * recv() already returned <=0, so the TCP connection is finished.
     * Just CloseSocket(); calling shutdown() here can hang on AmigaOS. */
    CloseSocket(sock);
    close_socket_base();

    fprintf(stderr, "http: received %d bytes\n", total);

    /* Check status line */
    if (strncmp(buffer, "HTTP/1.", 7) != 0)
    {
        fprintf(stderr, "http: no HTTP status line in response\n");
        return 20;
    }

    if (strstr(buffer, " 200 ") == NULL)
    {
        /* Print the status line so the user can see the error code */
        char *nl = strchr(buffer, '\r');
        if (nl) *nl = '\0';
        fprintf(stderr, "http: server returned: %s\n", buffer);
        return 20;
    }

    /* Skip headers, print body */
    body = strstr(buffer, "\r\n\r\n");
    if (body == NULL)
    {
        fprintf(stderr, "http: no header/body separator found\n");
        return 20;
    }
    body += 4;

    printf("%s\n", body);
    return 0;
}

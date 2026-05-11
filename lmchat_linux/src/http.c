/*
 * http.c -- tiny HTTP POST helper for lmchat(1).
 * From ELKS elkscmd/inet/urlget/http.c (v0.9.0) by way of urlget.
 *
 * Copyright (C) 2026 Spencer.  MIT; see LICENSE.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "http.h"

/* Write a string to fd */
static int wstr(int fd, char *s)
{
    return write(fd, s, strlen(s));
}

/* Send HTTP POST and read full response into buf (max len).
 * Returns pointer to body (after blank line) or NULL on error. */
char *http_post(int fd, char *host, int port, char *path, char *body)
{
    static char hdr[128];
    static char clen[32];
    int blen;

    blen = strlen(body);

    /* Request line + headers */
    wstr(fd, "POST ");
    wstr(fd, path);
    wstr(fd, " HTTP/1.0\r\n");

    sprintf(hdr, "Host: %s:%d\r\n", host, port);
    wstr(fd, hdr);
    wstr(fd, "Content-Type: application/json\r\n");
    sprintf(clen, "Content-Length: %d\r\n", blen);
    wstr(fd, clen);
    wstr(fd, "\r\n");

    /* Body */
    write(fd, body, blen);
    return NULL; /* caller reads response separately */
}

/* Read from fd into buf until EOF; return bytes read */
int http_read(int fd, char *buf, int maxlen)
{
    int total = 0, n;
    while (total < maxlen - 1) {
        n = read(fd, buf + total, maxlen - 1 - total);
        if (n <= 0) break;
        total += n;
    }
    buf[total] = '\0';
    return total;
}

/* Find start of HTTP body (after \r\n\r\n) */
char *http_body(char *buf)
{
    char *p = strstr(buf, "\r\n\r\n");
    return p ? p + 4 : buf;
}

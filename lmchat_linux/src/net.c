/*
 * net.c -- TCP connect/close for lmchat(1).
 * ELKS elkscmd/inet/urlget/net.c (v0.9.0): (C) 2000 M. Temari; ELKS H. Kalogirou.
 * lmchat glue: (C) 2026 Spencer.  MIT; see LICENSE.
 */
#include <sys/types.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "net.h"

int net_connect(char *host, int port)
{
    int fd, e;
    struct sockaddr_in addr;
    struct linger l;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    addr.sin_family      = AF_INET;
    addr.sin_port        = PORT_ANY;
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) goto err;

    l.l_onoff = 1; l.l_linger = 0;
    setsockopt(fd, SOL_SOCKET, SO_LINGER, &l, sizeof(l));

    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = in_gethostbyname(host);
    if (!addr.sin_addr.s_addr) goto err;
    if (in_connect(fd, (struct sockaddr *)&addr, sizeof(addr), 10) < 0) goto err;
    return fd;
err:
    e = errno; close(fd); errno = e; return -1;
}

void net_close(int fd, int err)
{
    if (!err) {
        struct linger l;
        l.l_onoff = 0; l.l_linger = 0;
        setsockopt(fd, SOL_SOCKET, SO_LINGER, &l, sizeof(l));
    }
    close(fd);
}

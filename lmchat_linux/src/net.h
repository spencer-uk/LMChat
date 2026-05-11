/* net.h */
#ifndef NET_H
#define NET_H

int  net_connect(char *host, int port);
void net_close(int fd, int err);

#endif

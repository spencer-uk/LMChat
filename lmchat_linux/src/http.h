/* http.h */
#ifndef HTTP_H
#define HTTP_H

char *http_post(int fd, char *host, int port, char *path, char *body);
int   http_read(int fd, char *buf, int maxlen);
char *http_body(char *buf);

#endif

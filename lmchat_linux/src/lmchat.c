/*
 * lmchat(1) -- LM Studio / OpenAI HTTP chat client for ELKS (8088).
 *
 * Copyright (C) 2026 Spencer.  MIT; see LICENSE (includes jsmn by S. Zaitsev).
 *
 * net/http follow ELKS urlget(1); JSON via jsmn.  ia16-elf-gcc -melks.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include "net.h"
#include "http.h"
#include "jsmn.h"

/* HTTP headers + JSON; LM Studio adds usage, stats, reasoning_content, etc. */
#define RBUF_SIZE  16384
#define BODY_SIZE  1024   /* request JSON body                        */
#define INPUT_SIZE  512   /* max user prompt length                   */
#define MAX_TOKENS  160   /* jsmn tokens for nested chat.completion JSON */

#define API_PATH "/v1/chat/completions"

#define MAX_FILTERED 16

static char rbuf[RBUF_SIZE];
static char body[BODY_SIZE];
static volatile int interrupted;
static FILE *logfp;

static void on_sigint(int sig)
{
    (void)sig;
    interrupted = 1;
}

/* Return index one past the token subtree rooted at idx. */
static int jsmn_skip(const jsmntok_t *t, int idx, int r)
{
    int i, next;

    if (idx >= r)
        return r;
    switch (t[idx].type) {
    case JSMN_STRING:
    case JSMN_PRIMITIVE:
        return idx + 1;
    case JSMN_OBJECT:
        next = idx + 1;
        for (i = 0; i < t[idx].size && next < r; i++) {
            next = jsmn_skip(t, next, r);
            next = jsmn_skip(t, next, r);
        }
        return next;
    case JSMN_ARRAY:
        next = idx + 1;
        for (i = 0; i < t[idx].size && next < r; i++)
            next = jsmn_skip(t, next, r);
        return next;
    default:
        return idx + 1;
    }
}

/* Escape a string for embedding in JSON: replace \ and " only. */
static void json_escape(char *dst, int dstlen, const char *src)
{
    int i = 0;
    while (*src && i < dstlen - 2) {
        if (*src == '\\' || *src == '"') dst[i++] = '\\';
        dst[i++] = *src++;
    }
    dst[i] = '\0';
}

/* Decode JSON string escapes in place (jsmn leaves \n as two chars). */
static int json_unescape(char *s)
{
    const char *p = s;
    char       *q = s;
    char        c;

    while (*p) {
        if (*p != '\\') {
            *q++ = *p++;
            continue;
        }
        p++;
        switch (*p) {
        case '"':  c = '"';  break;
        case '\\': c = '\\'; break;
        case '/':  c = '/';  break;
        case 'b':  c = '\b'; break;
        case 'f':  c = '\f'; break;
        case 'n':  c = '\n'; break;
        case 'r':  c = '\r'; break;
        case 't':  c = '\t'; break;
        case '\0': return -1;
        default:
            *q++ = '\\';
            if (*p)
                *q++ = *p++;
            continue;
        }
        if (*p)
            p++;
        *q++ = c;
    }
    *q = '\0';
    return 0;
}

/* Build the JSON POST body into body[]. Returns length. */
static int build_body(const char *model, const char *prompt)
{
    char esc[INPUT_SIZE * 2];
    json_escape(esc, sizeof(esc), prompt);
    return sprintf(body,
        "{\"model\":\"%s\","
        "\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}],"
        "\"stream\":false}",
        model, esc);
}

/* Extract assistant text from choices[].message.content (OpenAI shape).
 * Prefer "content" inside the "message" object; else first "content" string key.
 * Returns pointer into rbuf or NULL. */
static char *extract_content(char *json)
{
    jsmn_parser p;
    jsmntok_t   t[MAX_TOKENS];
    int r, i, j, klen, boundary, v;

    jsmn_init(&p);
    r = jsmn_parse(&p, json, strlen(json), t, MAX_TOKENS);
    if (r < 0) {
        if (r == JSMN_ERROR_NOMEM)
            fprintf(stderr, "response JSON too nested (token limit)\n");
        else if (r == JSMN_ERROR_PART)
            fprintf(stderr, "response JSON incomplete (truncated?)\n");
        else
            fprintf(stderr, "response JSON invalid\n");
        return NULL;
    }

    for (i = 0; i < r - 1; i++) {
        if (t[i].type != JSMN_STRING)
            continue;
        klen = t[i].end - t[i].start;
        if (klen == 7 && strncmp(json + t[i].start, "message", 7) == 0 &&
            t[i + 1].type == JSMN_OBJECT) {
            boundary = jsmn_skip(t, i + 1, r);
            for (j = i + 2; j < boundary && j < r - 1; ) {
                if (t[j].type != JSMN_STRING)
                    break;
                klen = t[j].end - t[j].start;
                v = j + 1;
                if (klen == 7 && strncmp(json + t[j].start, "content", 7) == 0 &&
                    t[v].type == JSMN_STRING) {
                    json[t[v].end] = '\0';
                    return json + t[v].start;
                }
                j = jsmn_skip(t, v, r);
            }
        }
    }

    /* Fallback: first "content" key with string value (older / odd shapes) */
    for (i = 0; i < r - 1; i++) {
        if (t[i].type == JSMN_STRING) {
            klen = t[i].end - t[i].start;
            if (klen == 7 && strncmp(json + t[i].start, "content", 7) == 0) {
                v = i + 1;
                if (t[v].type == JSMN_STRING) {
                    json[t[v].end] = '\0';
                    return json + t[v].start;
                }
            }
        }
    }
    return NULL;
}

/* Strip -o path from argv; returns filtered count or -1 on error. */
static int filter_args(int argc, char **argv, char **filtered, char **logpath_out)
{
    int i, nf;

    *logpath_out = NULL;
    for (i = 1, nf = 0; i < argc; ) {
        if (strcmp(argv[i], "-o") == 0) {
            if (i + 1 >= argc)
                return -1;
            *logpath_out = argv[i + 1];
            i += 2;
            continue;
        }
        if (nf >= MAX_FILTERED)
            return -1;
        filtered[nf++] = argv[i++];
    }
    return nf;
}

/* One round-trip: POST prompt, print assistant content. Returns 0 on success. */
static int chat_round(char *host, int port, char *model, char *prompt)
{
    char *json, *content;
    int fd, n;

    build_body(model, prompt);

    fd = net_connect(host, port);
    if (fd < 0) {
        perror("connect");
        return 1;
    }

    printf("Thinking...\n");
    fflush(stdout);
    http_post(fd, host, port, API_PATH, body);

    n = http_read(fd, rbuf, RBUF_SIZE);
    net_close(fd, n <= 0);

    if (n <= 0) {
        fprintf(stderr, "no response\n");
        return 1;
    }

    json    = http_body(rbuf);
    content = extract_content(json);

    if (!content) {
        fprintf(stderr, "could not parse response\n");
        return 0;
    }
    if (json_unescape(content) < 0) {
        fprintf(stderr, "bad escape in response content\n");
        return 0;
    }
    printf("AI: ");
    fputs(content, stdout);
    if (!content[0] || content[strlen(content) - 1] != '\n')
        putchar('\n');
    fflush(stdout);
    if (logfp) {
        fputs(content, logfp);
        fputs("\n\n", logfp);
        fflush(logfp);
    }

    return 0;
}

static int run_chat_loop(char *host, int port, char *model)
{
    char prompt[INPUT_SIZE];
    int n;

    signal(SIGINT, on_sigint);
    interrupted = 0;
    fprintf(stderr, "Chat mode (-i). Ctrl+C or EOF on stdin to exit.\n");
    while (!interrupted) {
        printf("You: ");
        fflush(stdout);
        if (!fgets(prompt, INPUT_SIZE, stdin))
            break;
        n = strlen(prompt);
        if (n > 0 && prompt[n - 1] == '\n')
            prompt[n - 1] = '\0';
        if (prompt[0] == '\0')
            continue;
        (void)chat_round(host, port, model, prompt);
    }
    if (interrupted)
        fprintf(stderr, "\n(interrupted)\n");
    return 0;
}

int main(int argc, char *argv[])
{
    char *host, *model, *filtered[MAX_FILTERED];
    char *logpath = NULL;
    char  prompt[INPUT_SIZE];
    int   port, n, chat_mode, nf, rc;

    logfp = NULL;
    rc    = 1;

    fprintf(stderr, "lmchat v1.33  --  LM Studio client (ELKS)\n");
    fprintf(stderr, "(c) 2026 Spencer  |  jsmn, ELKS bits: see LICENSE\n");
    fprintf(stderr, "API: %s\n\n", API_PATH);

    nf = filter_args(argc, argv, filtered, &logpath);
    if (nf < 0) {
        fprintf(stderr, "usage: lmchat [-o logfile] <host> <port> <model> [prompt|-i]\n"
            "  -o logfile   truncate at start; each reply appended (real newlines)\n"
            "  e.g. lmchat -o out.log 192.168.146.62 1234 granite-3b \"Hi!\"\n"
            "  e.g. lmchat -o out.log 192.168.146.62 1234 granite-3b -i\n");
        return 1;
    }
    if (nf < 3) {
        fprintf(stderr,
            "usage: lmchat [-o logfile] <host> <port> <model> [prompt|-i]\n"
            "  e.g. lmchat 192.168.146.62 1234 granite-3b \"Hi!\"\n"
            "  e.g. lmchat 192.168.146.62 1234 granite-3b -i\n");
        return 1;
    }
    if (nf > 4) {
        fprintf(stderr, "too many arguments (quote multi-word prompt)\n");
        return 1;
    }

    host  = filtered[0];
    port  = atoi(filtered[1]);
    model = filtered[2];

    chat_mode = (nf == 4 && strcmp(filtered[3], "-i") == 0);
    if (nf == 4 && !chat_mode) {
        strncpy(prompt, filtered[3], INPUT_SIZE - 1);
        prompt[INPUT_SIZE - 1] = '\0';
    }

    if (logpath) {
        logfp = fopen(logpath, "w");
        if (!logfp) {
            perror(logpath);
            return 1;
        }
    }

    if (chat_mode) {
        rc = run_chat_loop(host, port, model);
        goto done;
    }

    if (nf == 3) {
        printf("You: ");
        fflush(stdout);
        if (!fgets(prompt, INPUT_SIZE, stdin))
            goto done;
        n = strlen(prompt);
        if (n > 0 && prompt[n - 1] == '\n')
            prompt[n - 1] = '\0';
    }

    rc = chat_round(host, port, model, prompt);

done:
    if (logfp) {
        fclose(logfp);
        logfp = NULL;
    }
    return rc;
}

/*
 * jsmn - minimalistic JSON parser/tokenizer
 *
 * Source: https://github.com/zserge/jsmn
 * License: MIT (see LICENSE file)
 *
 * Compatible with C89. No dynamic memory allocation.
 * Only 2 API functions: jsmn_init() and jsmn_parse().
 * Tokens point into the original string (zero-copy).
 */
#ifndef JSMN_H
#define JSMN_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    JSMN_UNDEFINED = 0,
    JSMN_OBJECT    = 1,
    JSMN_ARRAY     = 2,
    JSMN_STRING    = 3,
    JSMN_PRIMITIVE = 4
} jsmntype_t;

enum jsmnerr {
    JSMN_ERROR_NOMEM = -1,  /* not enough tokens */
    JSMN_ERROR_INVAL = -2,  /* invalid character */
    JSMN_ERROR_PART  = -3   /* string too short  */
};

typedef struct {
    jsmntype_t type;
    int start;
    int end;
    int size;
#ifdef JSMN_PARENT_LINKS
    int parent;
#endif
} jsmntok_t;

typedef struct {
    unsigned int pos;
    unsigned int toknext;
    int toksuper;
} jsmn_parser;

void jsmn_init(jsmn_parser *parser);
int  jsmn_parse(jsmn_parser *parser, const char *js, unsigned int len,
                jsmntok_t *tokens, unsigned int num_tokens);

#ifndef JSMN_HEADER

static jsmntok_t *jsmn_alloc_token(jsmn_parser *parser,
    jsmntok_t *tokens, unsigned int num_tokens)
{
    jsmntok_t *tok;
    if (parser->toknext >= num_tokens) return NULL;
    tok = &tokens[parser->toknext++];
    tok->start = tok->end = -1;
    tok->size  = 0;
#ifdef JSMN_PARENT_LINKS
    tok->parent = -1;
#endif
    return tok;
}

static void jsmn_fill_token(jsmntok_t *token, jsmntype_t type,
    int start, int end)
{
    token->type  = type;
    token->start = start;
    token->end   = end;
    token->size  = 0;
}

static int jsmn_parse_primitive(jsmn_parser *parser, const char *js,
    unsigned int len, jsmntok_t *tokens, unsigned int num_tokens)
{
    jsmntok_t *token;
    int start = parser->pos;
    for (; parser->pos < len && js[parser->pos] != '\0'; parser->pos++) {
        char c = js[parser->pos];
        if (c == '\t' || c == '\r' || c == '\n' || c == ' ' ||
            c == ','  || c == ']'  || c == '}') goto found;
        if (c < 32 || c == 127) { parser->pos = start; return JSMN_ERROR_INVAL; }
    }
found:
    if (tokens == NULL) { parser->pos--; return 0; }
    token = jsmn_alloc_token(parser, tokens, num_tokens);
    if (!token) { parser->pos = start; return JSMN_ERROR_NOMEM; }
    jsmn_fill_token(token, JSMN_PRIMITIVE, start, parser->pos);
#ifdef JSMN_PARENT_LINKS
    token->parent = parser->toksuper;
#endif
    parser->pos--;
    return 0;
}

static int jsmn_parse_string(jsmn_parser *parser, const char *js,
    unsigned int len, jsmntok_t *tokens, unsigned int num_tokens)
{
    jsmntok_t *token;
    int start = parser->pos++;
    for (; parser->pos < len && js[parser->pos] != '\0'; parser->pos++) {
        char c = js[parser->pos];
        if (c == '\"') {
            if (tokens == NULL) return 0;
            token = jsmn_alloc_token(parser, tokens, num_tokens);
            if (!token) { parser->pos = start; return JSMN_ERROR_NOMEM; }
            jsmn_fill_token(token, JSMN_STRING, start + 1, parser->pos);
#ifdef JSMN_PARENT_LINKS
            token->parent = parser->toksuper;
#endif
            return 0;
        }
        if (c == '\\' && parser->pos + 1 < len) {
            parser->pos++;
            switch (js[parser->pos]) {
            case '\"': case '/': case '\\': case 'b':
            case 'f':  case 'r': case 'n':  case 't': break;
            case 'u':
                parser->pos++;
                { int i;
                  for (i = 0; i < 4 && parser->pos < len && js[parser->pos]; i++, parser->pos++) {
                      char h = js[parser->pos];
                      if (!((h >= '0' && h <= '9') || (h >= 'A' && h <= 'F') || (h >= 'a' && h <= 'f')))
                          { parser->pos = start; return JSMN_ERROR_INVAL; }
                  }
                  parser->pos--;
                }
                break;
            default: parser->pos = start; return JSMN_ERROR_INVAL;
            }
        }
    }
    parser->pos = start;
    return JSMN_ERROR_PART;
}

void jsmn_init(jsmn_parser *parser)
{
    parser->pos      = 0;
    parser->toknext  = 0;
    parser->toksuper = -1;
}

int jsmn_parse(jsmn_parser *parser, const char *js, unsigned int len,
               jsmntok_t *tokens, unsigned int num_tokens)
{
    int r, count = parser->toknext;
    jsmntok_t *token;
    unsigned int i;

    for (; parser->pos < len && js[parser->pos] != '\0'; parser->pos++) {
        char c = js[parser->pos];
        jsmntype_t type;

        switch (c) {
        case '{': case '[':
            count++;
            if (tokens == NULL) break;
            token = jsmn_alloc_token(parser, tokens, num_tokens);
            if (!token) return JSMN_ERROR_NOMEM;
            if (parser->toksuper != -1) {
                tokens[parser->toksuper].size++;
#ifdef JSMN_PARENT_LINKS
                token->parent = parser->toksuper;
#endif
            }
            token->type  = (c == '{') ? JSMN_OBJECT : JSMN_ARRAY;
            token->start = parser->pos;
            parser->toksuper = parser->toknext - 1;
            break;
        case '}': case ']':
            type = (c == '}') ? JSMN_OBJECT : JSMN_ARRAY;
            if (tokens == NULL) break;
            for (i = parser->toknext - 1; ; i--) {
                token = &tokens[i];
                if (token->start != -1 && token->end == -1) {
                    if (token->type != type) return JSMN_ERROR_INVAL;
                    parser->toksuper = -1;
                    token->end = parser->pos + 1;
                    break;
                }
                if (i == 0) break;
            }
            for (; i > 0; i--) {
                token = &tokens[i];
                if (token->start != -1 && token->end == -1) {
                    parser->toksuper = i;
                    break;
                }
            }
            break;
        case '\"':
            r = jsmn_parse_string(parser, js, len, tokens, num_tokens);
            if (r < 0) return r;
            count++;
            if (parser->toksuper != -1 && tokens != NULL)
                tokens[parser->toksuper].size++;
            break;
        case '\t': case '\r': case '\n': case ' ': break;
        case ':':
            parser->toksuper = parser->toknext - 1;
            break;
        case ',':
            if (tokens != NULL && parser->toksuper != -1) {
                jsmntype_t st = tokens[parser->toksuper].type;
                if (st != JSMN_ARRAY && st != JSMN_OBJECT) {
#ifdef JSMN_PARENT_LINKS
                    parser->toksuper = tokens[parser->toksuper].parent;
#else
                    for (i = parser->toknext - 1; i > 0; i--) {
                        if (tokens[i].type == JSMN_ARRAY || tokens[i].type == JSMN_OBJECT) {
                            if (tokens[i].start != -1 && tokens[i].end == -1) {
                                parser->toksuper = i; break;
                            }
                        }
                    }
#endif
                }
            }
            break;
        default:
            r = jsmn_parse_primitive(parser, js, len, tokens, num_tokens);
            if (r < 0) return r;
            count++;
            if (parser->toksuper != -1 && tokens != NULL)
                tokens[parser->toksuper].size++;
            break;
        }
    }
    if (tokens != NULL) {
        unsigned int j;
        for (j = parser->toknext - 1; j >= 0; j--) {
            if (tokens[j].start != -1 && tokens[j].end == -1)
                return JSMN_ERROR_PART;
            if (j == 0) break;
        }
    }
    return count;
}

#endif /* JSMN_HEADER */

#ifdef __cplusplus
}
#endif

#endif /* JSMN_H */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

static const char *NAMES[] = {
#define X(id, name, text) name,
    TOKEN_TABLE(X)
#undef X
};

static const char *SPELLINGS[] = {
#define X(id, name, text) text,
    TOKEN_TABLE(X)
#undef X
};

const char *token_name(TokenType t)
{
    return NAMES[t];
}

const char *token_spelling(TokenType t)
{
    return SPELLINGS[t];
}

char *token_display(TokenType t)
{
    switch (t) {
    case T_ID:
        return xstrdup("an identifier");
    case T_INT_LIT:
        return xstrdup("an integer");
    case T_FLOAT_LIT:
        return xstrdup("a decimal number");
    case T_STRING_LIT:
        return xstrdup("a string");
    case T_EOF:
        return xstrdup("end of file");
    default:
        return xsprintf("'%s'", SPELLINGS[t]);
    }
}

TokenType token_from_name(const char *name)
{
    for (int i = 0; i < T_COUNT; i++) {
        if (strcmp(NAMES[i], name) == 0) {
            return (TokenType)i;
        }
    }
    return T_COUNT;
}

void tokens_add(TokenList *list, TokenType type, const char *lexeme, int line, int col)
{
    Token t = {type, xstrdup(lexeme), line, col};
    VEC_PUSH(list->items, list->count, list->cap, t);
}

char *decode_string(const char *lexeme)
{
    size_t n = strlen(lexeme);
    Str s;
    str_init(&s);
    for (size_t i = 1; i + 1 < n; i++) {
        if (lexeme[i] == '\\') {
            i++;
            switch (lexeme[i]) {
            case 'n':
                str_addc(&s, '\n');
                break;
            case 't':
                str_addc(&s, '\t');
                break;
            default:
                str_addc(&s, lexeme[i]);
            }
        } else {
            str_addc(&s, lexeme[i]);
        }
    }
    return s.data;
}

int write_tokens(const TokenList *tokens, const char *path, const char *source_name)
{
    Str s;
    str_init(&s);
    str_add(&s, "# citu tokens v1\n");
    str_add(&s, "# line\tcol\ttype\tlexeme\n");
    str_addf(&s, "# source: %s\n", source_name);
    for (int i = 0; i < tokens->count; i++) {
        const Token *t = &tokens->items[i];
        str_addf(&s, "%d\t%d\t%s\t%s\n", t->line, t->col, token_name(t->type), t->lexeme);
    }
    int rc = write_file(path, s.data);
    free(s.data);
    return rc;
}

int read_tokens(const char *path, TokenList *tokens, char **source_name, char **problem)
{
    char *text = read_file(path);
    if (!text) {
        *problem = xsprintf("cannot read '%s'", path);
        return -1;
    }
    *source_name = xstrdup(path);
    int number = 0;
    char *line = text;
    while (*line) {
        char *end = strchr(line, '\n');
        if (end) {
            *end = '\0';
        }
        number++;
        if (strncmp(line, "# source: ", 10) == 0) {
            *source_name = xstrdup(line + 10);
        } else if (*line && *line != '#') {
            char *fields[4];
            char *p = line;
            int n = 0;
            fields[n++] = p;
            while (n < 4 && (p = strchr(p, '\t')) != NULL) {
                *p++ = '\0';
                fields[n++] = p;
            }
            TokenType type = n == 4 ? token_from_name(fields[2]) : T_COUNT;
            if (n < 4 || type == T_COUNT) {
                *problem = xsprintf("%s:%d: this is not a token file", path, number);
                return -1;
            }
            tokens_add(tokens, type, fields[3], atoi(fields[0]), atoi(fields[1]));
        }
        if (!end) {
            break;
        }
        line = end + 1;
    }
    if (tokens->count == 0 || tokens->items[tokens->count - 1].type != T_EOF) {
        *problem = xsprintf("%s: this is not a token file", path);
        return -1;
    }
    return 0;
}

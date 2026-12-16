#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

typedef struct {
    const char *src;
    size_t len;
    size_t pos;
    int line;
    int col;
    TokenList *tokens;
    ErrorList *errors;
} Lexer;

static int is_letter(int ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}

static int is_digit(int ch)
{
    return ch >= '0' && ch <= '9';
}

static int peek(const Lexer *lx, size_t k)
{
    size_t i = lx->pos + k;
    return i < lx->len ? (unsigned char)lx->src[i] : 0;
}

static int advance(Lexer *lx)
{
    int ch = (unsigned char)lx->src[lx->pos++];
    if (ch == '\n') {
        lx->line++;
        lx->col = 1;
    } else if ((ch & 0xC0) != 0x80) {
        lx->col++;
    }
    return ch;
}

static void add(Lexer *lx, TokenType type, size_t start, int line, int col)
{
    char *text = xstrndup(lx->src + start, lx->pos - start);
    tokens_add(lx->tokens, type, text, line, col);
    free(text);
}

static int at_include(const Lexer *lx)
{
    const char *word = "#include";
    size_t n = strlen(word);
    if (lx->pos + n > lx->len || strncmp(lx->src + lx->pos, word, n) != 0) {
        return 0;
    }
    int next = lx->pos + n < lx->len ? lx->src[lx->pos + n] : 0;
    return !is_letter(next) && !is_digit(next);
}

static void skip_line(Lexer *lx)
{
    while (lx->pos < lx->len && peek(lx, 0) != '\n') {
        advance(lx);
    }
}

static void block_comment(Lexer *lx, int line, int col)
{
    advance(lx);
    advance(lx);
    while (lx->pos < lx->len) {
        if (peek(lx, 0) == '*' && peek(lx, 1) == '/') {
            advance(lx);
            advance(lx);
            return;
        }
        advance(lx);
    }
    error_add(lx->errors, "lexical", line, col, "comment is not closed");
}

static void word(Lexer *lx, int line, int col)
{
    size_t start = lx->pos;
    while (is_letter(peek(lx, 0)) || is_digit(peek(lx, 0))) {
        advance(lx);
    }
    char *text = xstrndup(lx->src + start, lx->pos - start);
    TokenType type = T_ID;
    for (int t = T_INT; t <= T_PRINTF; t++) {
        if (strcmp(token_spelling((TokenType)t), text) == 0) {
            type = (TokenType)t;
            break;
        }
    }
    tokens_add(lx->tokens, type, text, line, col);
    free(text);
}

static void number(Lexer *lx, int line, int col)
{
    size_t start = lx->pos;
    while (is_digit(peek(lx, 0))) {
        advance(lx);
    }
    TokenType kind = T_INT_LIT;
    if (peek(lx, 0) == '.' && is_digit(peek(lx, 1))) {
        kind = T_FLOAT_LIT;
        advance(lx);
        while (is_digit(peek(lx, 0))) {
            advance(lx);
        }
    }
    if (is_letter(peek(lx, 0))) {
        while (is_letter(peek(lx, 0)) || is_digit(peek(lx, 0))) {
            advance(lx);
        }
        char *text = xstrndup(lx->src + start, lx->pos - start);
        error_add(lx->errors, "lexical", line, col, "invalid number '%s'", text);
        free(text);
        return;
    }
    if (kind == T_INT_LIT) {
        char *text = xstrndup(lx->src + start, lx->pos - start);
        errno = 0;
        strtoll(text, NULL, 10);
        if (errno == ERANGE) {
            error_add(lx->errors, "lexical", line, col, "integer '%s' is too large", text);
            free(text);
            return;
        }
        free(text);
    }
    add(lx, kind, start, line, col);
}

static void string(Lexer *lx, int line, int col)
{
    size_t start = lx->pos;
    advance(lx);
    for (;;) {
        int ch = peek(lx, 0);
        if (lx->pos >= lx->len || ch == '\n') {
            error_add(lx->errors, "lexical", line, col, "string is not closed");
            return;
        }
        if (ch == '"') {
            advance(lx);
            break;
        }
        if (ch == '\t') {
            error_add(lx->errors, "lexical", lx->line, lx->col, "tab inside a string, use \\t instead");
            advance(lx);
            continue;
        }
        if (ch == '\\') {
            int esc_line = lx->line;
            int esc_col = lx->col;
            advance(lx);
            int next = peek(lx, 0);
            if (lx->pos < lx->len && (next == 'n' || next == 't' || next == '"' || next == '\\')) {
                advance(lx);
            } else if (lx->pos < lx->len) {
                error_add(lx->errors, "lexical", esc_line, esc_col, "unknown escape '\\%c'", next);
            } else {
                error_add(lx->errors, "lexical", esc_line, esc_col, "unknown escape '\\'");
            }
            continue;
        }
        advance(lx);
    }
    add(lx, T_STRING_LIT, start, line, col);
}

static void symbol(Lexer *lx, int line, int col)
{
    int first = peek(lx, 0);
    int second = peek(lx, 1);
    if (second != 0) {
        char two[3] = {(char)first, (char)second, '\0'};
        for (int t = T_EQ; t <= T_SLASH_ASSIGN; t++) {
            if (strcmp(token_spelling((TokenType)t), two) == 0) {
                size_t start = lx->pos;
                advance(lx);
                advance(lx);
                add(lx, (TokenType)t, start, line, col);
                return;
            }
        }
    }
    size_t start = lx->pos;
    advance(lx);
    for (int t = T_PLUS; t <= T_SEMI; t++) {
        const char *s = token_spelling((TokenType)t);
        if (s[0] == first && s[1] == '\0') {
            add(lx, (TokenType)t, start, line, col);
            return;
        }
    }
    if (first >= 0xC0) {
        while ((peek(lx, 0) & 0xC0) == 0x80 && lx->pos < lx->len) {
            advance(lx);
        }
    }
    char *text = xstrndup(lx->src + start, lx->pos - start);
    error_add(lx->errors, "lexical", line, col, "illegal character '%s'", text);
    free(text);
}

void lex(const char *source, TokenList *tokens, ErrorList *errors)
{
    Lexer lx = {source, strlen(source), 0, 1, 1, tokens, errors};
    while (lx.pos < lx.len) {
        int ch = peek(&lx, 0);
        int line = lx.line;
        int col = lx.col;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            advance(&lx);
        } else if (ch == '/' && peek(&lx, 1) == '/') {
            skip_line(&lx);
        } else if (ch == '#' && at_include(&lx)) {
            skip_line(&lx);
        } else if (ch == '/' && peek(&lx, 1) == '*') {
            block_comment(&lx, line, col);
        } else if (is_letter(ch)) {
            word(&lx, line, col);
        } else if (is_digit(ch)) {
            number(&lx, line, col);
        } else if (ch == '"') {
            string(&lx, line, col);
        } else {
            symbol(&lx, line, col);
        }
    }
    tokens_add(tokens, T_EOF, "", lx.line, lx.col);
}

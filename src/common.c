#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "citu.h"

void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) {
        fprintf(stderr, "citu: out of memory\n");
        exit(2);
    }
    return p;
}

void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n ? n : 1);
    if (!p) {
        fprintf(stderr, "citu: out of memory\n");
        exit(2);
    }
    return p;
}

char *xstrdup(const char *s)
{
    return xstrndup(s, strlen(s));
}

char *xstrndup(const char *s, size_t n)
{
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static char *vformat(const char *fmt, va_list ap)
{
    va_list copy;
    va_copy(copy, ap);
    int n = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    char *p = xmalloc((size_t)n + 1);
    vsnprintf(p, (size_t)n + 1, fmt, ap);
    return p;
}

char *xsprintf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *p = vformat(fmt, ap);
    va_end(ap);
    return p;
}

void str_init(Str *s)
{
    s->cap = 64;
    s->len = 0;
    s->data = xmalloc(s->cap);
    s->data[0] = '\0';
}

void str_addn(Str *s, const char *text, size_t n)
{
    if (s->len + n + 1 > s->cap) {
        while (s->len + n + 1 > s->cap) {
            s->cap *= 2;
        }
        s->data = xrealloc(s->data, s->cap);
    }
    memcpy(s->data + s->len, text, n);
    s->len += n;
    s->data[s->len] = '\0';
}

void str_add(Str *s, const char *text)
{
    str_addn(s, text, strlen(text));
}

void str_addc(Str *s, char c)
{
    str_addn(s, &c, 1);
}

void str_addf(Str *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *p = vformat(fmt, ap);
    va_end(ap);
    str_add(s, p);
    free(p);
}

char *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    Str s;
    str_init(&s);
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        str_addn(&s, buf, n);
    }
    fclose(f);
    return s.data;
}

int write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f) {
        return -1;
    }
    fputs(text, f);
    return fclose(f);
}

int make_dirs(const char *path)
{
    char *copy = xstrdup(path);
    for (char *p = copy + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(copy, 0777) != 0 && errno != EEXIST) {
                free(copy);
                return -1;
            }
            *p = '/';
        }
    }
    int rc = mkdir(copy, 0777);
    free(copy);
    return (rc == 0 || errno == EEXIST) ? 0 : -1;
}

char *double_repr(double v)
{
    if (v != v) {
        return xstrdup("nan");
    }
    if (v == HUGE_VAL) {
        return xstrdup("inf");
    }
    if (v == -HUGE_VAL) {
        return xstrdup("-inf");
    }
    char buf[48];
    int prec;
    for (prec = 1; prec <= 17; prec++) {
        snprintf(buf, sizeof buf, "%.*e", prec - 1, v);
        if (strtod(buf, NULL) == v) {
            break;
        }
    }
    const char *p = buf;
    int negative = 0;
    if (*p == '-') {
        negative = 1;
        p++;
    }
    char digits[24];
    int nd = 0;
    while (*p && *p != 'e') {
        if (*p != '.') {
            digits[nd++] = *p;
        }
        p++;
    }
    digits[nd] = '\0';
    int exp10 = atoi(p + 1);
    int decpt = exp10 + 1;
    Str s;
    str_init(&s);
    if (negative) {
        str_addc(&s, '-');
    }
    if (decpt <= -4 || decpt > 16) {
        str_addc(&s, digits[0]);
        if (nd > 1) {
            str_addc(&s, '.');
            str_add(&s, digits + 1);
        }
        str_addf(&s, "e%c%02d", exp10 < 0 ? '-' : '+', exp10 < 0 ? -exp10 : exp10);
    } else if (decpt <= 0) {
        str_add(&s, "0.");
        for (int i = 0; i < -decpt; i++) {
            str_addc(&s, '0');
        }
        str_add(&s, digits);
    } else if (decpt >= nd) {
        str_add(&s, digits);
        for (int i = 0; i < decpt - nd; i++) {
            str_addc(&s, '0');
        }
        str_add(&s, ".0");
    } else {
        str_addn(&s, digits, (size_t)decpt);
        str_addc(&s, '.');
        str_add(&s, digits + decpt);
    }
    return s.data;
}

void error_add(ErrorList *list, const char *stage, int line, int col, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *message = vformat(fmt, ap);
    va_end(ap);
    Error e = {stage, message, line, col};
    VEC_PUSH(list->items, list->count, list->cap, e);
}

void error_print(const Error *e, const char *filename)
{
    if (e->line == 0) {
        fprintf(stderr, "%s: %s error: %s\n", filename, e->stage, e->message);
    } else {
        fprintf(stderr, "%s:%d:%d: %s error: %s\n", filename, e->line, e->col, e->stage, e->message);
    }
}

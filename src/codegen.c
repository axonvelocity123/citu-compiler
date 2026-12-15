#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

typedef struct {
    int is_float;
    long long i;
    double f;
} Val;

typedef struct {
    char *cont;
    char *brk;
} Loop;

static int optimize;
static int temp_count;
static int label_count;
static char **lines;
static int nlines;
static int clines;
static Loop *loops;
static int nloops;
static int cloops;

static char *expr(const Node *node, const char *dest);
static void stmt(const Node *node);

static void add_line(char *text)
{
    VEC_PUSH(lines, nlines, clines, text);
}

static void emit(const char *fmt, ...)
{
    va_list ap, copy;
    va_start(ap, fmt);
    va_copy(copy, ap);
    int n = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    char *text = xmalloc((size_t)n + 3);
    text[0] = ' ';
    text[1] = ' ';
    vsnprintf(text + 2, (size_t)n + 1, fmt, ap);
    va_end(ap);
    add_line(text);
}

static void put_label(const char *name)
{
    add_line(xsprintf("%s:", name));
}

static char *new_temp(void)
{
    temp_count++;
    return xsprintf("t%d", temp_count);
}

static char *new_label(void)
{
    label_count++;
    return xsprintf("L%d", label_count);
}

static char *quote(const char *text)
{
    Str s;
    str_init(&s);
    str_addc(&s, '"');
    for (const char *p = text; *p; p++) {
        switch (*p) {
        case '\n':
            str_add(&s, "\\n");
            break;
        case '\t':
            str_add(&s, "\\t");
            break;
        case '"':
            str_add(&s, "\\\"");
            break;
        case '\\':
            str_add(&s, "\\\\");
            break;
        default:
            str_addc(&s, *p);
        }
    }
    str_addc(&s, '"');
    return s.data;
}

static char *var_name(const char *name, int sym)
{
    return xsprintf("%s_%d", name, sym);
}

static const char *suffix(const char *type)
{
    return strcmp(type, "int") == 0 ? ".i" : ".f";
}

static const char *zero(const char *type)
{
    return strcmp(type, "int") == 0 ? "0" : "0.0";
}

static char *literal(const Val *v)
{
    return v->is_float ? double_repr(v->f) : xsprintf("%lld", v->i);
}

static double as_double(const Val *v)
{
    return v->is_float ? v->f : (double)v->i;
}

static int truthy(const Val *v)
{
    return v->is_float ? v->f != 0.0 : v->i != 0;
}

static Val make_int(long long i)
{
    Val v = {0, i, 0.0};
    return v;
}

static Val make_float(double f)
{
    Val v = {1, 0, f};
    return v;
}

static long long to_int(double d)
{
    if (d != d) {
        return 0;
    }
    if (d >= 9.2233720368547758e18) {
        return LLONG_MAX;
    }
    if (d <= -9.2233720368547758e18) {
        return LLONG_MIN;
    }
    return (long long)d;
}

static long long wrap_add(long long a, long long b)
{
    return (long long)((unsigned long long)a + (unsigned long long)b);
}

static long long wrap_sub(long long a, long long b)
{
    return (long long)((unsigned long long)a - (unsigned long long)b);
}

static long long wrap_mul(long long a, long long b)
{
    return (long long)((unsigned long long)a * (unsigned long long)b);
}

static int fold(const Node *node, Val *out);

static int fold_binary(const Node *node, Val a, Val b, Val *out)
{
    const char *op = node->text;
    if (strcmp(op, "&&") == 0) {
        *out = make_int(truthy(&a) && truthy(&b));
        return 1;
    }
    if (strcmp(op, "||") == 0) {
        *out = make_int(truthy(&a) || truthy(&b));
        return 1;
    }
    int both_int = !a.is_float && !b.is_float;
    if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 || strcmp(op, "<") == 0 ||
        strcmp(op, "<=") == 0 || strcmp(op, ">") == 0 || strcmp(op, ">=") == 0) {
        int r;
        if (both_int) {
            r = strcmp(op, "==") == 0 ? a.i == b.i
                : strcmp(op, "!=") == 0 ? a.i != b.i
                : strcmp(op, "<") == 0  ? a.i < b.i
                : strcmp(op, "<=") == 0 ? a.i <= b.i
                : strcmp(op, ">") == 0  ? a.i > b.i
                                        : a.i >= b.i;
        } else {
            double x = as_double(&a);
            double y = as_double(&b);
            r = strcmp(op, "==") == 0 ? x == y
                : strcmp(op, "!=") == 0 ? x != y
                : strcmp(op, "<") == 0  ? x < y
                : strcmp(op, "<=") == 0 ? x <= y
                : strcmp(op, ">") == 0  ? x > y
                                        : x >= y;
        }
        *out = make_int(r);
        return 1;
    }
    if (strcmp(op, "+") == 0) {
        *out = both_int ? make_int(wrap_add(a.i, b.i)) : make_float(as_double(&a) + as_double(&b));
        return 1;
    }
    if (strcmp(op, "-") == 0) {
        *out = both_int ? make_int(wrap_sub(a.i, b.i)) : make_float(as_double(&a) - as_double(&b));
        return 1;
    }
    if (strcmp(op, "*") == 0) {
        *out = both_int ? make_int(wrap_mul(a.i, b.i)) : make_float(as_double(&a) * as_double(&b));
        return 1;
    }
    if (as_double(&b) == 0.0) {
        return 0;
    }
    if (strcmp(op, "/") == 0) {
        if (node->type && strcmp(node->type, "float") == 0) {
            *out = make_float(as_double(&a) / as_double(&b));
        } else if (b.i == -1) {
            *out = make_int(wrap_sub(0, a.i));
        } else {
            *out = make_int(a.i / b.i);
        }
        return 1;
    }
    *out = make_int(b.i == -1 ? 0 : a.i % b.i);
    return 1;
}

static int fold(const Node *node, Val *out)
{
    switch (node->kind) {
    case K_IntLit:
        *out = make_int(node->ival);
        return 1;
    case K_FloatLit:
        *out = make_float(node->fval);
        return 1;
    case K_Cast: {
        Val v;
        if (!fold(node->a, &v)) {
            return 0;
        }
        if (strcmp(node->text, "float") == 0) {
            *out = make_float(as_double(&v));
        } else {
            *out = make_int(v.is_float ? to_int(v.f) : v.i);
        }
        return 1;
    }
    case K_Unary: {
        Val v;
        if (!fold(node->a, &v)) {
            return 0;
        }
        if (strcmp(node->text, "!") == 0) {
            *out = make_int(truthy(&v) ? 0 : 1);
        } else {
            *out = v.is_float ? make_float(-v.f) : make_int(wrap_sub(0, v.i));
        }
        return 1;
    }
    case K_Binary: {
        Val a, b;
        if (!fold(node->a, &a) || !fold(node->b, &b)) {
            return 0;
        }
        return fold_binary(node, a, b, out);
    }
    default:
        return 0;
    }
}

static char *target(const char *dest)
{
    return dest ? xstrdup(dest) : new_temp();
}

static char *short_circuit(const Node *node, const char *dest)
{
    char *result = target(dest);
    char *end = new_label();
    if (strcmp(node->text, "&&") == 0) {
        char *fail = new_label();
        char *left = expr(node->a, NULL);
        emit("iffalse %s %s", left, fail);
        char *right = expr(node->b, NULL);
        emit("iffalse %s %s", right, fail);
        emit("%s = 1", result);
        emit("goto %s", end);
        put_label(fail);
        emit("%s = 0", result);
    } else {
        char *hit = new_label();
        char *left = expr(node->a, NULL);
        emit("iftrue %s %s", left, hit);
        char *right = expr(node->b, NULL);
        emit("iftrue %s %s", right, hit);
        emit("%s = 0", result);
        emit("goto %s", end);
        put_label(hit);
        emit("%s = 1", result);
    }
    put_label(end);
    return result;
}

static const char *arith_name(const char *op)
{
    if (strcmp(op, "+") == 0) {
        return "add";
    }
    if (strcmp(op, "-") == 0) {
        return "sub";
    }
    if (strcmp(op, "*") == 0) {
        return "mul";
    }
    if (strcmp(op, "/") == 0) {
        return "div";
    }
    return "mod";
}

static const char *rel_name(const char *op)
{
    if (strcmp(op, "==") == 0) {
        return "eq";
    }
    if (strcmp(op, "!=") == 0) {
        return "ne";
    }
    if (strcmp(op, "<") == 0) {
        return "lt";
    }
    if (strcmp(op, "<=") == 0) {
        return "le";
    }
    if (strcmp(op, ">") == 0) {
        return "gt";
    }
    if (strcmp(op, ">=") == 0) {
        return "ge";
    }
    return NULL;
}

static char *call(const Node *node, int want_result, const char *dest)
{
    char **operands = xmalloc(sizeof(char *) * (size_t)(node->count + 1));
    for (int i = 0; i < node->count; i++) {
        operands[i] = expr(node->list[i], NULL);
    }
    for (int i = 0; i < node->count; i++) {
        emit("param %s", operands[i]);
    }
    if (want_result && strcmp(node->type, "void") != 0) {
        char *temp = target(dest);
        emit("%s = call %s %d", temp, node->name, node->count);
        return temp;
    }
    emit("call %s %d", node->name, node->count);
    return NULL;
}

static char *expr(const Node *node, const char *dest)
{
    if (optimize && (node->kind == K_Unary || node->kind == K_Binary || node->kind == K_Cast)) {
        Val v;
        if (fold(node, &v)) {
            return literal(&v);
        }
    }
    switch (node->kind) {
    case K_IntLit:
        return xsprintf("%lld", node->ival);
    case K_FloatLit:
        return double_repr(node->fval);
    case K_Var:
        return var_name(node->name, node->sym);
    case K_Cast: {
        char *operand = expr(node->a, NULL);
        char *temp = target(dest);
        emit("%s = %s %s", temp, strcmp(node->text, "float") == 0 ? "itof" : "ftoi", operand);
        return temp;
    }
    case K_Unary: {
        char *operand = expr(node->a, NULL);
        char *temp = target(dest);
        if (strcmp(node->text, "!") == 0) {
            emit("%s = not %s", temp, operand);
        } else {
            emit("%s = neg%s %s", temp, suffix(node->type), operand);
        }
        return temp;
    }
    case K_Binary: {
        if (strcmp(node->text, "&&") == 0 || strcmp(node->text, "||") == 0) {
            return short_circuit(node, dest);
        }
        char *left = expr(node->a, NULL);
        char *right = expr(node->b, NULL);
        char *temp = target(dest);
        const char *rel = rel_name(node->text);
        if (rel) {
            emit("%s = %s%s %s %s", temp, rel, suffix(node->a->type), left, right);
        } else {
            emit("%s = %s%s %s %s", temp, arith_name(node->text), suffix(node->type), left, right);
        }
        return temp;
    }
    case K_Call:
        return call(node, 1, dest);
    default:
        return xstrdup("0");
    }
}

static void assign(const char *dest, const Node *value)
{
    char *operand = optimize ? expr(value, dest) : expr(value, NULL);
    if (strcmp(operand, dest) != 0) {
        emit("%s = %s", dest, operand);
    }
}

static void push_loop(char *cont, char *brk)
{
    Loop l = {cont, brk};
    VEC_PUSH(loops, nloops, cloops, l);
}

static void stmt(const Node *node)
{
    switch (node->kind) {
    case K_Block:
        for (int i = 0; i < node->count; i++) {
            stmt(node->list[i]);
        }
        break;
    case K_VarDecl: {
        char *dest = var_name(node->name, node->sym);
        if (!node->a) {
            emit("%s = %s", dest, zero(node->text));
        } else {
            assign(dest, node->a);
        }
        break;
    }
    case K_Assign:
        assign(var_name(node->name, node->sym), node->a);
        break;
    case K_Printf: {
        char **operands = xmalloc(sizeof(char *) * (size_t)(node->count + 1));
        for (int i = 0; i < node->count; i++) {
            operands[i] = expr(node->list[i], NULL);
        }
        for (int i = 0; i < node->count; i++) {
            emit("param %s", operands[i]);
        }
        char *q = quote(node->text);
        emit("printf %s %d", q, node->count);
        break;
    }
    case K_If: {
        char *cond = expr(node->a, NULL);
        if (!node->c) {
            char *end = new_label();
            emit("iffalse %s %s", cond, end);
            stmt(node->b);
            put_label(end);
            break;
        }
        char *else_label = new_label();
        char *end = new_label();
        emit("iffalse %s %s", cond, else_label);
        stmt(node->b);
        emit("goto %s", end);
        put_label(else_label);
        stmt(node->c);
        put_label(end);
        break;
    }
    case K_While: {
        char *top = new_label();
        char *end = new_label();
        put_label(top);
        char *cond = expr(node->a, NULL);
        emit("iffalse %s %s", cond, end);
        push_loop(top, end);
        stmt(node->b);
        nloops--;
        emit("goto %s", top);
        put_label(end);
        break;
    }
    case K_For: {
        char *top = new_label();
        char *step = new_label();
        char *end = new_label();
        if (node->a) {
            stmt(node->a);
        }
        put_label(top);
        if (node->b) {
            char *cond = expr(node->b, NULL);
            emit("iffalse %s %s", cond, end);
        }
        push_loop(step, end);
        stmt(node->d);
        nloops--;
        put_label(step);
        if (node->c) {
            stmt(node->c);
        }
        emit("goto %s", top);
        put_label(end);
        break;
    }
    case K_Break:
        emit("goto %s", loops[nloops - 1].brk);
        break;
    case K_Continue:
        emit("goto %s", loops[nloops - 1].cont);
        break;
    case K_Return:
        if (!node->a) {
            emit("return");
        } else {
            char *value = expr(node->a, NULL);
            emit("return %s", value);
        }
        break;
    case K_ExprStmt:
        call(node->a, 0, NULL);
        break;
    default:
        break;
    }
}

static void function(const Node *fn)
{
    temp_count = 0;
    Str head;
    str_init(&head);
    str_addf(&head, "func %s", fn->name);
    for (int i = 0; i < fn->count; i++) {
        char *p = var_name(fn->list[i]->name, fn->list[i]->sym);
        str_addf(&head, " %s", p);
    }
    add_line(head.data);
    const Node *body = fn->a;
    for (int i = 0; i < body->count; i++) {
        stmt(body->list[i]);
    }
    const char *last = lines[nlines - 1];
    while (*last == ' ') {
        last++;
    }
    if (!(optimize && strncmp(last, "return", 6) == 0)) {
        if (strcmp(fn->text, "void") == 0) {
            emit("return");
        } else {
            emit("return %s", zero(fn->text));
        }
    }
    add_line(xstrdup("endfunc"));
}

char *generate(const Node *program, int level_two)
{
    optimize = level_two;
    temp_count = 0;
    label_count = 0;
    lines = NULL;
    nlines = 0;
    clines = 0;
    nloops = 0;
    add_line(xstrdup("# citu tac v1"));
    add_line(xsprintf("# source: %s", program->text));
    add_line(xsprintf("# level: %d", optimize ? 2 : 1));
    for (int i = 0; i < program->count; i++) {
        function(program->list[i]);
    }
    Str out;
    str_init(&out);
    for (int i = 0; i < nlines; i++) {
        str_add(&out, lines[i]);
        str_addc(&out, '\n');
    }
    return out.data;
}

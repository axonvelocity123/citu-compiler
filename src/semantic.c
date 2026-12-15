#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

static SymbolTable *table;
static ErrorList *errors;
static const Node *func;
static int loop_depth;

#define ERR(node, ...) error_add(errors, "semantic", (node)->line, (node)->col, __VA_ARGS__)

static int is(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

static int numeric(const char *type)
{
    return is(type, "int") || is(type, "float");
}

static const char *describe(const char *type)
{
    return is(type, "void") ? "a void value" : type;
}

typedef struct {
    char *text;
    char letter;
    char *flags;
} Spec;

static int scan_specs(const char *s, Spec **out)
{
    Spec *specs = NULL;
    int count = 0;
    int cap = 0;
    size_t i = 0;
    while (s[i]) {
        if (s[i] != '%') {
            i++;
            continue;
        }
        size_t start = i;
        size_t j = i + 1;
        if (s[j] == '-' || s[j] == '0') {
            j++;
        }
        while (isdigit((unsigned char)s[j])) {
            j++;
        }
        if (s[j] == '.' && isdigit((unsigned char)s[j + 1])) {
            j++;
            while (isdigit((unsigned char)s[j])) {
                j++;
            }
        }
        size_t flags_end = j;
        char letter = 0;
        if (isalpha((unsigned char)s[j]) || s[j] == '%') {
            letter = s[j];
            j++;
        }
        i = j;
        if (letter == '%' && flags_end == start + 1) {
            continue;
        }
        Spec spec = {xstrndup(s + start, j - start), letter, xstrndup(s + start + 1, flags_end - start - 1)};
        VEC_PUSH(specs, count, cap, spec);
    }
    *out = specs;
    return count;
}

static const char *expr(Node *node);
static void stmt(Node *node);

static Node *cast(Node *node, const char *target)
{
    Node *c = node_new(K_Cast, node->line, node->col);
    c->text = xstrdup(target);
    c->a = node;
    c->type = xstrdup(target);
    return c;
}

static Node *coerce(Node *node, const char *target, const char *what)
{
    const char *have = node->type;
    if (is(have, "error") || is(have, target)) {
        return node;
    }
    if (numeric(have) && numeric(target)) {
        return cast(node, target);
    }
    ERR(node, "%s: expected %s but found %s", what, target, describe(have));
    return node;
}

static void condition(Node *node, const char *word)
{
    const char *t = expr(node);
    if (!numeric(t) && !is(t, "error")) {
        ERR(node, "condition of '%s' must be a number but found %s", word, describe(t));
    }
}

static const char *expr_call(Node *node)
{
    for (int i = 0; i < node->count; i++) {
        expr(node->list[i]);
    }
    Symbol *sym = table_lookup(table, node->name);
    if (!sym) {
        ERR(node, "function '%s' is not declared", node->name);
        return "error";
    }
    if (!is(sym->kind, "func")) {
        ERR(node, "'%s' is not a function", node->name);
        return "error";
    }
    node->sym = sym->id;
    if (node->count != sym->nparams) {
        ERR(node, "'%s' takes %d argument(s) but got %d", node->name, sym->nparams, node->count);
        return sym->type;
    }
    for (int i = 0; i < sym->nparams; i++) {
        char *what = xsprintf("argument %d of '%s'", i + 1, node->name);
        node->list[i] = coerce(node->list[i], sym->params[i], what);
        free(what);
    }
    return sym->type;
}

static const char *expr_binary(Node *node)
{
    const char *lt = expr(node->a);
    const char *rt = expr(node->b);
    const char *op = node->text;
    if (is(lt, "error") || is(rt, "error")) {
        return "error";
    }
    if (!numeric(lt)) {
        ERR(node, "operator '%s' needs numbers but found %s", op, describe(lt));
        return "error";
    }
    if (!numeric(rt)) {
        ERR(node, "operator '%s' needs numbers but found %s", op, describe(rt));
        return "error";
    }
    if (is(op, "&&") || is(op, "||")) {
        return "int";
    }
    if (is(op, "%")) {
        if (!is(lt, "int") || !is(rt, "int")) {
            ERR(node, "operator '%%' works only on int values");
            return "error";
        }
        return "int";
    }
    if (!is(lt, rt)) {
        if (is(lt, "int")) {
            node->a = cast(node->a, "float");
        } else {
            node->b = cast(node->b, "float");
        }
    }
    if (is(op, "==") || is(op, "!=") || is(op, "<") || is(op, "<=") || is(op, ">") || is(op, ">=")) {
        return "int";
    }
    return (is(lt, "float") || is(rt, "float")) ? "float" : "int";
}

static const char *expr_inner(Node *node)
{
    switch (node->kind) {
    case K_IntLit:
        return "int";
    case K_FloatLit:
        return "float";
    case K_Var: {
        Symbol *sym = table_lookup(table, node->name);
        if (!sym) {
            ERR(node, "'%s' is not declared", node->name);
            return "error";
        }
        if (is(sym->kind, "func")) {
            ERR(node, "'%s' is a function, call it with ()", node->name);
            return "error";
        }
        node->sym = sym->id;
        return sym->type;
    }
    case K_Unary: {
        const char *t = expr(node->a);
        if (is(t, "error")) {
            return "error";
        }
        if (!numeric(t)) {
            ERR(node, "operator '%s' needs a number but found %s", node->text, describe(t));
            return "error";
        }
        return is(node->text, "!") ? "int" : t;
    }
    case K_Binary:
        return expr_binary(node);
    case K_Call:
        return expr_call(node);
    default:
        return "error";
    }
}

static const char *expr(Node *node)
{
    const char *t = expr_inner(node);
    node->type = xstrdup(t);
    return node->type;
}

static void stmt_printf(Node *node)
{
    for (int i = 0; i < node->count; i++) {
        expr(node->list[i]);
    }
    Spec *specs;
    int n = scan_specs(node->text, &specs);
    for (int i = 0; i < n; i++) {
        if (specs[i].letter != 'd' && specs[i].letter != 'f') {
            ERR(node, "unsupported format '%s', only %%d, %%f and %%%% can be used", specs[i].text);
            return;
        }
        if (specs[i].letter == 'd' && strchr(specs[i].flags, '.')) {
            ERR(node, "'%s': a precision is only allowed with %%f", specs[i].text);
            return;
        }
    }
    if (n != node->count) {
        ERR(node, "printf has %d format(s) but %d argument(s)", n, node->count);
        return;
    }
    for (int i = 0; i < n; i++) {
        const char *want = specs[i].letter == 'd' ? "int" : "float";
        const Node *arg = node->list[i];
        if (!is(arg->type, want) && !is(arg->type, "error")) {
            ERR(arg, "printf argument %d: '%s' needs %s but found %s", i + 1, specs[i].text, want,
                describe(arg->type));
        }
    }
}

static void stmt(Node *node)
{
    switch (node->kind) {
    case K_Block: {
        char *owner = xsprintf("block@%d", node->line);
        table_enter(table, owner);
        free(owner);
        for (int i = 0; i < node->count; i++) {
            stmt(node->list[i]);
        }
        table_exit(table);
        break;
    }
    case K_VarDecl: {
        if (node->a) {
            expr(node->a);
            char *what = xsprintf("initial value of '%s'", node->name);
            node->a = coerce(node->a, node->text, what);
            free(what);
        }
        Symbol *old = NULL;
        Symbol *sym = table_declare(table, node->name, "var", node->text, node->line, NULL, 0, &old);
        if (!sym) {
            ERR(node, "'%s' is already declared in this scope (line %d)", node->name, old->line);
        } else {
            node->sym = sym->id;
        }
        break;
    }
    case K_Assign: {
        expr(node->a);
        Symbol *sym = table_lookup(table, node->name);
        if (!sym) {
            ERR(node, "'%s' is not declared", node->name);
            break;
        }
        if (is(sym->kind, "func")) {
            ERR(node, "'%s' is a function, it cannot be assigned to", node->name);
            break;
        }
        node->sym = sym->id;
        char *what = xsprintf("assignment to '%s'", node->name);
        node->a = coerce(node->a, sym->type, what);
        free(what);
        break;
    }
    case K_Printf:
        stmt_printf(node);
        break;
    case K_If:
        condition(node->a, "agar");
        stmt(node->b);
        if (node->c) {
            stmt(node->c);
        }
        break;
    case K_While:
        condition(node->a, "jabtak");
        loop_depth++;
        stmt(node->b);
        loop_depth--;
        break;
    case K_For: {
        char *owner = xsprintf("keliye@%d", node->line);
        table_enter(table, owner);
        free(owner);
        if (node->a) {
            stmt(node->a);
        }
        if (node->b) {
            condition(node->b, "keliye");
        }
        if (node->c) {
            stmt(node->c);
        }
        loop_depth++;
        stmt(node->d);
        loop_depth--;
        table_exit(table);
        break;
    }
    case K_Break:
        if (loop_depth == 0) {
            ERR(node, "'toro' is not inside a loop");
        }
        break;
    case K_Continue:
        if (loop_depth == 0) {
            ERR(node, "'lagerho' is not inside a loop");
        }
        break;
    case K_Return: {
        const char *ret = func->text;
        if (node->a) {
            expr(node->a);
        }
        if (is(ret, "void")) {
            if (node->a) {
                ERR(node, "function '%s' is void, it cannot return a value", func->name);
            }
            break;
        }
        if (!node->a) {
            ERR(node, "function '%s' must return %s", func->name, ret);
            break;
        }
        char *what = xsprintf("return value of '%s'", func->name);
        node->a = coerce(node->a, ret, what);
        free(what);
        break;
    }
    case K_ExprStmt:
        expr(node->a);
        break;
    default:
        break;
    }
}

static void declare_functions(Node *program)
{
    for (int i = 0; i < program->count; i++) {
        Node *fn = program->list[i];
        char **params = xmalloc(sizeof(char *) * (size_t)(fn->count + 1));
        for (int p = 0; p < fn->count; p++) {
            params[p] = fn->list[p]->text;
        }
        Symbol *old = NULL;
        Symbol *sym = table_declare(table, fn->name, "func", fn->text, fn->line, params, fn->count, &old);
        if (!sym) {
            ERR(fn, "function '%s' is already defined on line %d", fn->name, old->line);
        } else {
            fn->sym = sym->id;
        }
    }
}

static void check_main(void)
{
    Symbol *sym = table_lookup(table, "main");
    if (!sym) {
        error_add(errors, "semantic", 1, 1, "program has no 'main' function");
    } else if (!is(sym->kind, "func") || !is(sym->type, "int") || sym->nparams > 0) {
        error_add(errors, "semantic", sym->line, 1, "'main' must be declared as: int kaam main()");
    }
}

static void check_function(Node *fn)
{
    func = fn;
    table_enter(table, fn->name);
    for (int i = 0; i < fn->count; i++) {
        Node *p = fn->list[i];
        Symbol *old = NULL;
        Symbol *sym = table_declare(table, p->name, "param", p->text, p->line, NULL, 0, &old);
        if (!sym) {
            ERR(p, "parameter '%s' is repeated", p->name);
        } else {
            p->sym = sym->id;
        }
    }
    const Node *body = fn->a;
    for (int i = 0; i < body->count; i++) {
        stmt(body->list[i]);
    }
    table_exit(table);
}

void analyze(Node *program, SymbolTable *t, ErrorList *errs)
{
    table = t;
    errors = errs;
    func = NULL;
    loop_depth = 0;
    table_init(t);
    declare_functions(program);
    check_main();
    for (int i = 0; i < program->count; i++) {
        check_function(program->list[i]);
    }
}

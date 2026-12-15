#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

Scope *table_enter(SymbolTable *t, const char *owner)
{
    Scope *scope = xmalloc(sizeof *scope);
    memset(scope, 0, sizeof *scope);
    scope->id = t->nscopes;
    scope->parent_id = t->depth ? t->stack[t->depth - 1]->id : -1;
    scope->owner = xstrdup(owner);
    VEC_PUSH(t->scopes, t->nscopes, t->cscopes, scope);
    VEC_PUSH(t->stack, t->depth, t->cstack, scope);
    return scope;
}

void table_init(SymbolTable *t)
{
    memset(t, 0, sizeof *t);
    table_enter(t, "global");
}

void table_exit(SymbolTable *t)
{
    t->depth--;
}

static Symbol *find_in(const Scope *scope, const char *name)
{
    for (int i = 0; i < scope->count; i++) {
        if (strcmp(scope->syms[i]->name, name) == 0) {
            return scope->syms[i];
        }
    }
    return NULL;
}

Symbol *table_lookup(const SymbolTable *t, const char *name)
{
    for (int i = t->depth - 1; i >= 0; i--) {
        Symbol *s = find_in(t->stack[i], name);
        if (s) {
            return s;
        }
    }
    return NULL;
}

Symbol *table_declare(SymbolTable *t, const char *name, const char *kind, const char *type,
                      int line, char **params, int nparams, Symbol **previous)
{
    Scope *scope = t->stack[t->depth - 1];
    Symbol *old = find_in(scope, name);
    if (old) {
        *previous = old;
        return NULL;
    }
    Symbol *sym = xmalloc(sizeof *sym);
    sym->id = t->nall + 1;
    sym->name = xstrdup(name);
    sym->kind = kind;
    sym->type = type;
    sym->scope_id = scope->id;
    sym->line = line;
    sym->params = params;
    sym->nparams = nparams;
    VEC_PUSH(scope->syms, scope->count, scope->cap, sym);
    VEC_PUSH(t->all, t->nall, t->call, sym);
    return sym;
}

int table_write(const SymbolTable *t, const char *path)
{
    Str s;
    str_init(&s);
    str_add(&s, "# citu symbol table v1\n");
    str_add(&s, "# SCOPE\tid\tparent\towner\n");
    str_add(&s, "# SYMBOL\tid\tscope\tname\tkind\ttype\tline\tparams\n");
    for (int i = 0; i < t->nscopes; i++) {
        const Scope *sc = t->scopes[i];
        if (sc->parent_id < 0) {
            str_addf(&s, "SCOPE\t%d\t-\t%s\n", sc->id, sc->owner);
        } else {
            str_addf(&s, "SCOPE\t%d\t%d\t%s\n", sc->id, sc->parent_id, sc->owner);
        }
    }
    for (int i = 0; i < t->nall; i++) {
        const Symbol *sym = t->all[i];
        str_addf(&s, "SYMBOL\t%d\t%d\t%s\t%s\t%s\t%d\t", sym->id, sym->scope_id, sym->name, sym->kind,
                 sym->type, sym->line);
        if (sym->nparams == 0) {
            str_addc(&s, '-');
        }
        for (int p = 0; p < sym->nparams; p++) {
            str_addf(&s, p ? ",%s" : "%s", sym->params[p]);
        }
        str_addc(&s, '\n');
    }
    int rc = write_file(path, s.data);
    free(s.data);
    return rc;
}

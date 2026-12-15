#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

static const char *KIND_NAMES[] = {
#define X(name) #name,
    KIND_TABLE(X)
#undef X
};

const char *kind_name(NodeKind kind)
{
    return KIND_NAMES[kind];
}

Node *node_new(NodeKind kind, int line, int col)
{
    Node *n = xmalloc(sizeof *n);
    memset(n, 0, sizeof *n);
    n->kind = kind;
    n->line = line;
    n->col = col;
    return n;
}

void node_push(Node *parent, Node *child)
{
    VEC_PUSH(parent->list, parent->count, parent->cap, child);
}

typedef struct {
    Str *s;
    int level;
    int first;
} Obj;

static void write_node(Str *s, const Node *n, int level);

static void indent(Str *s, int level)
{
    for (int i = 0; i < level * 2; i++) {
        str_addc(s, ' ');
    }
}

static void put_string(Str *s, const char *text)
{
    str_addc(s, '"');
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        switch (*p) {
        case '"':
            str_add(s, "\\\"");
            break;
        case '\\':
            str_add(s, "\\\\");
            break;
        case '\n':
            str_add(s, "\\n");
            break;
        case '\r':
            str_add(s, "\\r");
            break;
        case '\t':
            str_add(s, "\\t");
            break;
        case '\b':
            str_add(s, "\\b");
            break;
        case '\f':
            str_add(s, "\\f");
            break;
        default:
            if (*p < 0x20) {
                str_addf(s, "\\u%04x", *p);
            } else {
                str_addc(s, (char)*p);
            }
        }
    }
    str_addc(s, '"');
}

static void obj_key(Obj *o, const char *key)
{
    str_add(o->s, o->first ? "\n" : ",\n");
    o->first = 0;
    indent(o->s, o->level + 1);
    str_addf(o->s, "\"%s\": ", key);
}

static void obj_open(Obj *o, Str *s, int level, const Node *n)
{
    o->s = s;
    o->level = level;
    o->first = 1;
    str_addc(s, '{');
    obj_key(o, "kind");
    put_string(s, kind_name(n->kind));
    obj_key(o, "line");
    str_addf(s, "%d", n->line);
    obj_key(o, "col");
    str_addf(s, "%d", n->col);
}

static void obj_text(Obj *o, const char *key, const char *text)
{
    obj_key(o, key);
    put_string(o->s, text);
}

static void obj_node(Obj *o, const char *key, const Node *child)
{
    obj_key(o, key);
    if (child) {
        write_node(o->s, child, o->level + 1);
    } else {
        str_add(o->s, "null");
    }
}

static void obj_list(Obj *o, const char *key, const Node *parent)
{
    obj_key(o, key);
    if (parent->count == 0) {
        str_add(o->s, "[]");
        return;
    }
    str_add(o->s, "[\n");
    for (int i = 0; i < parent->count; i++) {
        indent(o->s, o->level + 2);
        write_node(o->s, parent->list[i], o->level + 2);
        str_add(o->s, i + 1 < parent->count ? ",\n" : "\n");
    }
    indent(o->s, o->level + 1);
    str_addc(o->s, ']');
}

static void write_node(Str *s, const Node *n, int level)
{
    Obj o;
    obj_open(&o, s, level, n);
    int has_sym = 0;
    switch (n->kind) {
    case K_Program:
        obj_text(&o, "source", n->text);
        obj_list(&o, "functions", n);
        break;
    case K_Function:
        obj_text(&o, "name", n->name);
        obj_text(&o, "ret_type", n->text);
        obj_list(&o, "params", n);
        obj_node(&o, "body", n->a);
        has_sym = 1;
        break;
    case K_Param:
        obj_text(&o, "name", n->name);
        obj_text(&o, "var_type", n->text);
        has_sym = 1;
        break;
    case K_Block:
        obj_list(&o, "body", n);
        break;
    case K_VarDecl:
        obj_text(&o, "var_type", n->text);
        obj_text(&o, "name", n->name);
        obj_node(&o, "init", n->a);
        has_sym = 1;
        break;
    case K_Assign:
        obj_text(&o, "name", n->name);
        obj_node(&o, "value", n->a);
        has_sym = 1;
        break;
    case K_Printf:
        obj_text(&o, "format", n->text);
        obj_list(&o, "args", n);
        break;
    case K_If:
        obj_node(&o, "cond", n->a);
        obj_node(&o, "then", n->b);
        obj_node(&o, "orelse", n->c);
        break;
    case K_While:
        obj_node(&o, "cond", n->a);
        obj_node(&o, "body", n->b);
        break;
    case K_For:
        obj_node(&o, "init", n->a);
        obj_node(&o, "cond", n->b);
        obj_node(&o, "update", n->c);
        obj_node(&o, "body", n->d);
        break;
    case K_Break:
    case K_Continue:
        break;
    case K_Return:
        obj_node(&o, "value", n->a);
        break;
    case K_ExprStmt:
        obj_node(&o, "expr", n->a);
        break;
    case K_IntLit:
        obj_key(&o, "value");
        str_addf(s, "%lld", n->ival);
        break;
    case K_FloatLit: {
        obj_key(&o, "value");
        char *text = double_repr(n->fval);
        str_add(s, text);
        free(text);
        break;
    }
    case K_Var:
        obj_text(&o, "name", n->name);
        has_sym = 1;
        break;
    case K_Unary:
        obj_text(&o, "op", n->text);
        obj_node(&o, "operand", n->a);
        break;
    case K_Binary:
        obj_text(&o, "op", n->text);
        obj_node(&o, "left", n->a);
        obj_node(&o, "right", n->b);
        break;
    case K_Call:
        obj_text(&o, "name", n->name);
        obj_list(&o, "args", n);
        has_sym = 1;
        break;
    case K_Cast:
        obj_text(&o, "to", n->text);
        obj_node(&o, "expr", n->a);
        break;
    default:
        break;
    }
    if (has_sym && n->sym) {
        obj_key(&o, "sym");
        str_addf(s, "%d", n->sym);
    }
    if (n->type) {
        obj_text(&o, "type", n->type);
    }
    str_addc(s, '\n');
    indent(s, level);
    str_addc(s, '}');
}

int write_ast(const Node *root, const char *path)
{
    Str s;
    str_init(&s);
    write_node(&s, root, 0);
    str_addc(&s, '\n');
    int rc = write_file(path, s.data);
    free(s.data);
    return rc;
}

typedef enum { J_NULL, J_NUM, J_STR, J_ARR, J_OBJ } JType;

typedef struct JVal JVal;

struct JVal {
    JType type;
    char *text;
    int is_float;
    JVal **items;
    char **keys;
    int count;
    int cap;
    int kcap;
};

static const char *jp;
static char *jproblem;

static void jfail(const char *message)
{
    if (!jproblem) {
        jproblem = xstrdup(message);
    }
}

static void jspace(void)
{
    while (*jp == ' ' || *jp == '\n' || *jp == '\t' || *jp == '\r') {
        jp++;
    }
}

static char *jstring(void)
{
    Str s;
    str_init(&s);
    jp++;
    while (*jp && *jp != '"') {
        if (*jp == '\\') {
            jp++;
            switch (*jp) {
            case 'n':
                str_addc(&s, '\n');
                break;
            case 'r':
                str_addc(&s, '\r');
                break;
            case 't':
                str_addc(&s, '\t');
                break;
            case 'b':
                str_addc(&s, '\b');
                break;
            case 'f':
                str_addc(&s, '\f');
                break;
            case 'u': {
                unsigned code = (unsigned)strtoul(xstrndup(jp + 1, 4), NULL, 16);
                jp += 4;
                if (code < 0x80) {
                    str_addc(&s, (char)code);
                } else if (code < 0x800) {
                    str_addc(&s, (char)(0xC0 | (code >> 6)));
                    str_addc(&s, (char)(0x80 | (code & 0x3F)));
                } else {
                    str_addc(&s, (char)(0xE0 | (code >> 12)));
                    str_addc(&s, (char)(0x80 | ((code >> 6) & 0x3F)));
                    str_addc(&s, (char)(0x80 | (code & 0x3F)));
                }
                break;
            }
            default:
                str_addc(&s, *jp);
            }
            jp++;
        } else {
            str_addc(&s, *jp++);
        }
    }
    if (*jp != '"') {
        jfail("unterminated string");
    } else {
        jp++;
    }
    return s.data;
}

static JVal *jnew(JType type)
{
    JVal *v = xmalloc(sizeof *v);
    memset(v, 0, sizeof *v);
    v->type = type;
    return v;
}

static JVal *jvalue(void)
{
    jspace();
    if (jproblem) {
        return NULL;
    }
    if (*jp == '{') {
        JVal *v = jnew(J_OBJ);
        jp++;
        jspace();
        if (*jp == '}') {
            jp++;
            return v;
        }
        for (;;) {
            jspace();
            if (*jp != '"') {
                jfail("expected a key");
                return v;
            }
            char *key = jstring();
            jspace();
            if (*jp != ':') {
                jfail("expected ':'");
                return v;
            }
            jp++;
            JVal *item = jvalue();
            if (jproblem) {
                return v;
            }
            if (v->count == v->kcap) {
                v->kcap = v->kcap ? v->kcap * 2 : 8;
                v->keys = xrealloc(v->keys, (size_t)v->kcap * sizeof *v->keys);
            }
            v->keys[v->count] = key;
            VEC_PUSH(v->items, v->count, v->cap, item);
            jspace();
            if (*jp == ',') {
                jp++;
                continue;
            }
            if (*jp == '}') {
                jp++;
                return v;
            }
            jfail("expected ',' or '}'");
            return v;
        }
    }
    if (*jp == '[') {
        JVal *v = jnew(J_ARR);
        jp++;
        jspace();
        if (*jp == ']') {
            jp++;
            return v;
        }
        for (;;) {
            JVal *item = jvalue();
            if (jproblem) {
                return v;
            }
            VEC_PUSH(v->items, v->count, v->cap, item);
            jspace();
            if (*jp == ',') {
                jp++;
                continue;
            }
            if (*jp == ']') {
                jp++;
                return v;
            }
            jfail("expected ',' or ']'");
            return v;
        }
    }
    if (*jp == '"') {
        JVal *v = jnew(J_STR);
        v->text = jstring();
        return v;
    }
    if (strncmp(jp, "null", 4) == 0) {
        jp += 4;
        return jnew(J_NULL);
    }
    if (*jp == '-' || (*jp >= '0' && *jp <= '9')) {
        JVal *v = jnew(J_NUM);
        const char *start = jp;
        jp++;
        while ((*jp >= '0' && *jp <= '9') || *jp == '.' || *jp == 'e' || *jp == 'E' || *jp == '+' || *jp == '-') {
            if (*jp == '.' || *jp == 'e' || *jp == 'E') {
                v->is_float = 1;
            }
            jp++;
        }
        v->text = xstrndup(start, (size_t)(jp - start));
        return v;
    }
    jfail("unexpected character");
    return NULL;
}

static JVal *jget(const JVal *obj, const char *key)
{
    for (int i = 0; i < obj->count; i++) {
        if (strcmp(obj->keys[i], key) == 0) {
            return obj->items[i];
        }
    }
    return NULL;
}

typedef struct {
    const char *text;
    const char *a;
    const char *b;
    const char *c;
    const char *d;
    const char *list;
} Layout;

static Layout layout_of(NodeKind kind)
{
    switch (kind) {
    case K_Program:
        return (Layout){"source", NULL, NULL, NULL, NULL, "functions"};
    case K_Function:
        return (Layout){"ret_type", "body", NULL, NULL, NULL, "params"};
    case K_Param:
        return (Layout){"var_type", NULL, NULL, NULL, NULL, NULL};
    case K_Block:
        return (Layout){NULL, NULL, NULL, NULL, NULL, "body"};
    case K_VarDecl:
        return (Layout){"var_type", "init", NULL, NULL, NULL, NULL};
    case K_Assign:
        return (Layout){NULL, "value", NULL, NULL, NULL, NULL};
    case K_Printf:
        return (Layout){"format", NULL, NULL, NULL, NULL, "args"};
    case K_If:
        return (Layout){NULL, "cond", "then", "orelse", NULL, NULL};
    case K_While:
        return (Layout){NULL, "cond", "body", NULL, NULL, NULL};
    case K_For:
        return (Layout){NULL, "init", "cond", "update", "body", NULL};
    case K_Return:
        return (Layout){NULL, "value", NULL, NULL, NULL, NULL};
    case K_ExprStmt:
        return (Layout){NULL, "expr", NULL, NULL, NULL, NULL};
    case K_Unary:
        return (Layout){"op", "operand", NULL, NULL, NULL, NULL};
    case K_Binary:
        return (Layout){"op", "left", "right", NULL, NULL, NULL};
    case K_Call:
        return (Layout){NULL, NULL, NULL, NULL, NULL, "args"};
    case K_Cast:
        return (Layout){"to", "expr", NULL, NULL, NULL, NULL};
    default:
        return (Layout){NULL, NULL, NULL, NULL, NULL, NULL};
    }
}

static Node *build(const JVal *obj);

static Node *build_child(const JVal *obj, const char *key)
{
    if (!key) {
        return NULL;
    }
    JVal *v = jget(obj, key);
    if (!v || v->type != J_OBJ) {
        return NULL;
    }
    return build(v);
}

static Node *build(const JVal *obj)
{
    if (obj->type != J_OBJ) {
        jfail("expected an object");
        return NULL;
    }
    JVal *kind_val = jget(obj, "kind");
    JVal *line_val = jget(obj, "line");
    JVal *col_val = jget(obj, "col");
    if (!kind_val || kind_val->type != J_STR || !line_val || !col_val) {
        jfail("a node has no kind, line or col");
        return NULL;
    }
    NodeKind kind = K_COUNT;
    for (int k = 0; k < K_COUNT; k++) {
        if (strcmp(KIND_NAMES[k], kind_val->text) == 0) {
            kind = (NodeKind)k;
        }
    }
    if (kind == K_COUNT) {
        jfail("unknown node kind");
        return NULL;
    }
    Node *n = node_new(kind, atoi(line_val->text), atoi(col_val->text));
    Layout lay = layout_of(kind);
    JVal *v;
    if ((v = jget(obj, "name")) && v->type == J_STR) {
        n->name = xstrdup(v->text);
    }
    if (lay.text && (v = jget(obj, lay.text)) && v->type == J_STR) {
        n->text = xstrdup(v->text);
    }
    if ((v = jget(obj, "type")) && v->type == J_STR) {
        n->type = xstrdup(v->text);
    }
    if ((v = jget(obj, "sym")) && v->type == J_NUM) {
        n->sym = atoi(v->text);
    }
    if (kind == K_IntLit && (v = jget(obj, "value")) && v->type == J_NUM) {
        n->ival = strtoll(v->text, NULL, 10);
    }
    if (kind == K_FloatLit && (v = jget(obj, "value")) && v->type == J_NUM) {
        n->fval = strtod(v->text, NULL);
    }
    n->a = build_child(obj, lay.a);
    n->b = build_child(obj, lay.b);
    n->c = build_child(obj, lay.c);
    n->d = build_child(obj, lay.d);
    if (lay.list && (v = jget(obj, lay.list)) && v->type == J_ARR) {
        for (int i = 0; i < v->count; i++) {
            Node *child = build(v->items[i]);
            if (!child) {
                return NULL;
            }
            node_push(n, child);
        }
    }
    return n;
}

Node *read_ast(const char *path, char **problem)
{
    char *text = read_file(path);
    if (!text) {
        *problem = xsprintf("cannot read '%s'", path);
        return NULL;
    }
    jp = text;
    jproblem = NULL;
    JVal *root = jvalue();
    Node *tree = NULL;
    if (!jproblem && root) {
        tree = build(root);
    }
    if (!tree || jproblem) {
        *problem = xsprintf("%s: this is not a valid syntax tree file (%s)", path,
                            jproblem ? jproblem : "bad content");
        return NULL;
    }
    return tree;
}

#include <ctype.h>
#include <limits.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

#define MAX_STEPS 5000000L
#define MAX_DEPTH 400

typedef struct {
    int is_float;
    long long i;
    double f;
} Value;

typedef enum { OP_COPY, OP_BINARY, OP_UNARY, OP_GOTO, OP_IFFALSE, OP_IFTRUE, OP_PARAM, OP_CALL, OP_RETURN, OP_PRINTF } Op;

typedef enum { B_ADD, B_SUB, B_MUL, B_DIV, B_MOD, B_EQ, B_NE, B_LT, B_LE, B_GT, B_GE } BinOp;

typedef enum { U_NEG, U_NOT, U_ITOF, U_FTOI } UnOp;

typedef struct {
    int is_const;
    int slot;
    Value k;
} Operand;

typedef struct {
    Op op;
    int sub;
    int as_float;
    Operand a;
    Operand b;
    int dest;
    int has_dest;
    int has_value;
    char *label;
    int target;
    char *name;
    int callee;
    int count;
    char *fmt;
} Inst;

typedef struct {
    char *name;
    int index;
} Label;

typedef struct {
    char *name;
    int nparams;
    char **slots;
    int nslots;
    int cslots;
    Inst *code;
    int ncode;
    int ccode;
    Label *labels;
    int nlabels;
    int clabels;
} Func;

static Func *funcs;
static int nfuncs;
static int cfuncs;
static long steps;
static int depth;
static jmp_buf bail;
static char *fault_message;

static void fault(const char *fmt, const char *arg)
{
    fault_message = xsprintf(fmt, arg ? arg : "");
    longjmp(bail, 1);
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

static double as_double(Value v)
{
    return v.is_float ? v.f : (double)v.i;
}

static long long as_int(Value v)
{
    return v.is_float ? to_int(v.f) : v.i;
}

static Value int_value(long long i)
{
    Value v = {0, i, 0.0};
    return v;
}

static Value float_value(double f)
{
    Value v = {1, 0, f};
    return v;
}

static char *unquote(const char *text)
{
    size_t n = strlen(text);
    Str s;
    str_init(&s);
    for (size_t i = 1; i + 1 < n; i++) {
        if (text[i] == '\\' && i + 2 < n) {
            i++;
            str_addc(&s, text[i] == 'n' ? '\n' : text[i] == 't' ? '\t' : text[i]);
        } else {
            str_addc(&s, text[i]);
        }
    }
    return s.data;
}

static int is_literal(const char *tok)
{
    return isdigit((unsigned char)tok[0]) || tok[0] == '-' || tok[0] == '.' || strcmp(tok, "inf") == 0 ||
           strcmp(tok, "nan") == 0;
}

static int slot_of(Func *f, const char *name)
{
    for (int i = 0; i < f->nslots; i++) {
        if (strcmp(f->slots[i], name) == 0) {
            return i;
        }
    }
    char *copy = xstrdup(name);
    VEC_PUSH(f->slots, f->nslots, f->cslots, copy);
    return f->nslots - 1;
}

static Operand operand(Func *f, const char *tok)
{
    Operand o;
    memset(&o, 0, sizeof o);
    if (is_literal(tok)) {
        o.is_const = 1;
        if (strpbrk(tok, ".eEin") != NULL) {
            o.k = float_value(strtod(tok, NULL));
        } else {
            o.k = int_value(strtoll(tok, NULL, 10));
        }
    } else {
        o.slot = slot_of(f, tok);
    }
    return o;
}

static int binary_op(const char *text, int *as_float)
{
    static const char *names[] = {"add", "sub", "mul", "div", "mod", "eq", "ne", "lt", "le", "gt", "ge"};
    const char *dot = strchr(text, '.');
    if (!dot || (dot[1] != 'i' && dot[1] != 'f') || dot[2] != '\0') {
        return -1;
    }
    *as_float = dot[1] == 'f';
    for (int i = 0; i < 11; i++) {
        if (strlen(names[i]) == (size_t)(dot - text) && strncmp(text, names[i], (size_t)(dot - text)) == 0) {
            return i;
        }
    }
    return -1;
}

static int unary_op(const char *text)
{
    if (strcmp(text, "neg.i") == 0 || strcmp(text, "neg.f") == 0) {
        return U_NEG;
    }
    if (strcmp(text, "not") == 0) {
        return U_NOT;
    }
    if (strcmp(text, "itof") == 0) {
        return U_ITOF;
    }
    if (strcmp(text, "ftoi") == 0) {
        return U_FTOI;
    }
    return -1;
}

static int split(char *text, char **parts, int max)
{
    int n = 0;
    char *p = text;
    while (*p && n < max) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (!*p) {
            break;
        }
        parts[n++] = p;
        while (*p && *p != ' ' && *p != '\t') {
            p++;
        }
        if (*p) {
            *p++ = '\0';
        }
    }
    return n;
}

static int parse_instruction(Func *f, const char *line, Inst *in)
{
    memset(in, 0, sizeof *in);
    in->callee = -1;
    if (strncmp(line, "printf ", 7) == 0) {
        const char *rest = line + 7;
        while (*rest == ' ') {
            rest++;
        }
        const char *last = strrchr(rest, ' ');
        if (!last || *rest != '"') {
            return -1;
        }
        char *quoted = xstrndup(rest, (size_t)(last - rest));
        in->op = OP_PRINTF;
        in->fmt = unquote(quoted);
        in->count = atoi(last + 1);
        return 0;
    }
    char *copy = xstrdup(line);
    char *parts[8];
    int n = split(copy, parts, 8);
    if (n == 0) {
        return -1;
    }
    const char *head = parts[0];
    if (strcmp(head, "goto") == 0 && n == 2) {
        in->op = OP_GOTO;
        in->label = parts[1];
    } else if ((strcmp(head, "iffalse") == 0 || strcmp(head, "iftrue") == 0) && n == 3) {
        in->op = strcmp(head, "iffalse") == 0 ? OP_IFFALSE : OP_IFTRUE;
        in->a = operand(f, parts[1]);
        in->label = parts[2];
    } else if (strcmp(head, "param") == 0 && n == 2) {
        in->op = OP_PARAM;
        in->a = operand(f, parts[1]);
    } else if (strcmp(head, "call") == 0 && n == 3) {
        in->op = OP_CALL;
        in->name = parts[1];
        in->count = atoi(parts[2]);
    } else if (strcmp(head, "return") == 0 && n <= 2) {
        in->op = OP_RETURN;
        if (n == 2) {
            in->has_value = 1;
            in->a = operand(f, parts[1]);
        }
    } else if (n >= 3 && strcmp(parts[1], "=") == 0) {
        in->dest = slot_of(f, parts[0]);
        in->has_dest = 1;
        int rhs = n - 2;
        char **r = parts + 2;
        if (rhs == 1) {
            in->op = OP_COPY;
            in->a = operand(f, r[0]);
        } else if (strcmp(r[0], "call") == 0 && rhs == 3) {
            in->op = OP_CALL;
            in->name = r[1];
            in->count = atoi(r[2]);
        } else if (rhs == 2) {
            in->op = OP_UNARY;
            in->sub = unary_op(r[0]);
            in->a = operand(f, r[1]);
            if (in->sub < 0) {
                return -1;
            }
        } else if (rhs == 3) {
            in->op = OP_BINARY;
            in->sub = binary_op(r[0], &in->as_float);
            in->a = operand(f, r[1]);
            in->b = operand(f, r[2]);
            if (in->sub < 0) {
                return -1;
            }
        } else {
            return -1;
        }
    } else {
        return -1;
    }
    return 0;
}

static int resolve(Func *f, char **problem)
{
    for (int i = 0; i < f->ncode; i++) {
        Inst *in = &f->code[i];
        if (in->op == OP_GOTO || in->op == OP_IFFALSE || in->op == OP_IFTRUE) {
            int found = -1;
            for (int l = 0; l < f->nlabels; l++) {
                if (strcmp(f->labels[l].name, in->label) == 0) {
                    found = f->labels[l].index;
                }
            }
            if (found < 0) {
                *problem = xsprintf("function '%s' jumps to the unknown label '%s'", f->name, in->label);
                return -1;
            }
            in->target = found;
        }
    }
    return 0;
}

static int load(const char *path, char **problem)
{
    char *text = read_file(path);
    if (!text) {
        *problem = xsprintf("cannot read '%s'", path);
        return -1;
    }
    Func *current = NULL;
    int number = 0;
    char *line = text;
    while (*line) {
        char *end = strchr(line, '\n');
        if (end) {
            *end = '\0';
        }
        number++;
        while (*line == ' ' || *line == '\t') {
            line++;
        }
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0 || line[0] == '#') {
        } else if (strncmp(line, "func ", 5) == 0) {
            char *parts[64];
            char *copy = xstrdup(line);
            int n = split(copy, parts, 64);
            if (n < 2) {
                *problem = xsprintf("line %d: this is not a valid TAC file", number);
                return -1;
            }
            Func f;
            memset(&f, 0, sizeof f);
            f.name = parts[1];
            for (int i = 2; i < n; i++) {
                slot_of(&f, parts[i]);
            }
            f.nparams = n - 2;
            VEC_PUSH(funcs, nfuncs, cfuncs, f);
            current = &funcs[nfuncs - 1];
        } else if (strcmp(line, "endfunc") == 0) {
            if (!current || resolve(current, problem) != 0) {
                if (!*problem) {
                    *problem = xsprintf("line %d: this is not a valid TAC file", number);
                }
                return -1;
            }
            current = NULL;
        } else if (!current) {
            *problem = xsprintf("line %d: this is not a valid TAC file", number);
            return -1;
        } else if (line[len - 1] == ':' && !strchr(line, ' ')) {
            Label l = {xstrndup(line, len - 1), current->ncode};
            VEC_PUSH(current->labels, current->nlabels, current->clabels, l);
        } else {
            Inst in;
            if (parse_instruction(current, line, &in) != 0) {
                *problem = xsprintf("line %d: this is not a valid TAC file", number);
                return -1;
            }
            VEC_PUSH(current->code, current->ncode, current->ccode, in);
        }
        if (!end) {
            break;
        }
        line = end + 1;
    }
    for (int i = 0; i < nfuncs; i++) {
        for (int j = 0; j < funcs[i].ncode; j++) {
            Inst *in = &funcs[i].code[j];
            if (in->op == OP_CALL) {
                for (int k = 0; k < nfuncs; k++) {
                    if (strcmp(funcs[k].name, in->name) == 0) {
                        in->callee = k;
                    }
                }
            }
        }
    }
    return 0;
}

static Value fetch(const Value *frame, const Operand *o)
{
    return o->is_const ? o->k : frame[o->slot];
}

static Value binary(int op, int as_float, Value x, Value y)
{
    if (as_float) {
        double a = as_double(x);
        double b = as_double(y);
        switch (op) {
        case B_ADD:
            return float_value(a + b);
        case B_SUB:
            return float_value(a - b);
        case B_MUL:
            return float_value(a * b);
        case B_DIV:
            if (b == 0.0) {
                fault("division by zero", NULL);
            }
            return float_value(a / b);
        case B_EQ:
            return int_value(a == b);
        case B_NE:
            return int_value(a != b);
        case B_LT:
            return int_value(a < b);
        case B_LE:
            return int_value(a <= b);
        case B_GT:
            return int_value(a > b);
        case B_GE:
            return int_value(a >= b);
        default:
            fault("modulo is only defined for int values", NULL);
        }
    }
    long long a = as_int(x);
    long long b = as_int(y);
    switch (op) {
    case B_ADD:
        return int_value((long long)((unsigned long long)a + (unsigned long long)b));
    case B_SUB:
        return int_value((long long)((unsigned long long)a - (unsigned long long)b));
    case B_MUL:
        return int_value((long long)((unsigned long long)a * (unsigned long long)b));
    case B_DIV:
        if (b == 0) {
            fault("division by zero", NULL);
        }
        if (b == -1) {
            return int_value((long long)(0ULL - (unsigned long long)a));
        }
        return int_value(a / b);
    case B_MOD:
        if (b == 0) {
            fault("division by zero", NULL);
        }
        return int_value(b == -1 ? 0 : a % b);
    case B_EQ:
        return int_value(a == b);
    case B_NE:
        return int_value(a != b);
    case B_LT:
        return int_value(a < b);
    case B_LE:
        return int_value(a <= b);
    case B_GT:
        return int_value(a > b);
    default:
        return int_value(a >= b);
    }
}

static Value unary(int op, Value a)
{
    switch (op) {
    case U_NEG:
        return a.is_float ? float_value(-a.f) : int_value((long long)(0ULL - (unsigned long long)a.i));
    case U_NOT:
        return int_value((a.is_float ? a.f != 0.0 : a.i != 0) ? 0 : 1);
    case U_ITOF:
        return float_value(as_double(a));
    default:
        return int_value(as_int(a));
    }
}

static void print_formatted(const char *fmt, const Value *values, int count)
{
    int used = 0;
    for (size_t i = 0; fmt[i];) {
        if (fmt[i] != '%') {
            putchar(fmt[i++]);
            continue;
        }
        size_t j = i + 1;
        if (fmt[j] == '-' || fmt[j] == '0') {
            j++;
        }
        while (isdigit((unsigned char)fmt[j])) {
            j++;
        }
        if (fmt[j] == '.' && isdigit((unsigned char)fmt[j + 1])) {
            j++;
            while (isdigit((unsigned char)fmt[j])) {
                j++;
            }
        }
        size_t flags_end = j;
        char letter = 0;
        if (isalpha((unsigned char)fmt[j]) || fmt[j] == '%') {
            letter = fmt[j++];
        }
        if (letter == '%' && flags_end == i + 1) {
            putchar('%');
        } else if (letter == 'd' || letter == 'f') {
            if (used >= count) {
                fault("printf needs more values than it was given", NULL);
            }
            char spec[48];
            snprintf(spec, sizeof spec, "%.*s%s", (int)(flags_end - i), fmt + i, letter == 'd' ? "lld" : "f");
            if (letter == 'd') {
                printf(spec, as_int(values[used]));
            } else {
                printf(spec, as_double(values[used]));
            }
            used++;
        } else {
            fault("unsupported printf format", NULL);
        }
        i = j;
    }
}

static int call_function(int index, const Value *args, int nargs, Value *result)
{
    Func *f = &funcs[index];
    depth++;
    if (depth > MAX_DEPTH) {
        fault("too many nested calls (stack overflow)", NULL);
    }
    Value *frame = calloc((size_t)f->nslots + 1, sizeof(Value));
    for (int i = 0; i < nargs && i < f->nparams; i++) {
        frame[i] = args[i];
    }
    Value *pending = NULL;
    int npending = 0;
    int cpending = 0;
    int returned = 0;
    int pc = 0;
    while (pc < f->ncode) {
        steps++;
        if (steps > MAX_STEPS) {
            fault("program ran for too long (possible infinite loop)", NULL);
        }
        const Inst *in = &f->code[pc++];
        switch (in->op) {
        case OP_COPY:
            frame[in->dest] = fetch(frame, &in->a);
            break;
        case OP_BINARY:
            frame[in->dest] = binary(in->sub, in->as_float, fetch(frame, &in->a), fetch(frame, &in->b));
            break;
        case OP_UNARY:
            frame[in->dest] = unary(in->sub, fetch(frame, &in->a));
            break;
        case OP_GOTO:
            pc = in->target;
            break;
        case OP_IFFALSE: {
            Value v = fetch(frame, &in->a);
            if (!(v.is_float ? v.f != 0.0 : v.i != 0)) {
                pc = in->target;
            }
            break;
        }
        case OP_IFTRUE: {
            Value v = fetch(frame, &in->a);
            if (v.is_float ? v.f != 0.0 : v.i != 0) {
                pc = in->target;
            }
            break;
        }
        case OP_PARAM: {
            Value v = fetch(frame, &in->a);
            VEC_PUSH(pending, npending, cpending, v);
            break;
        }
        case OP_CALL: {
            if (in->callee < 0) {
                fault("call to unknown function '%s'", in->name);
            }
            int count = in->count > npending ? npending : in->count;
            Value value = int_value(0);
            call_function(in->callee, count ? pending + (npending - count) : NULL, count, &value);
            npending -= count;
            if (in->has_dest) {
                frame[in->dest] = value;
            }
            break;
        }
        case OP_RETURN:
            if (in->has_value) {
                *result = fetch(frame, &in->a);
                returned = 1;
            }
            pc = f->ncode;
            break;
        case OP_PRINTF: {
            int count = in->count > npending ? npending : in->count;
            print_formatted(in->fmt, count ? pending + (npending - count) : NULL, count);
            npending -= count;
            break;
        }
        }
    }
    depth--;
    free(frame);
    free(pending);
    return returned;
}

int run_tac(const char *path, Error *failure)
{
    char *problem = NULL;
    failure->stage = "runtime";
    failure->line = 0;
    failure->col = 0;
    if (load(path, &problem) != 0) {
        failure->stage = "tac";
        failure->message = problem;
        return -1;
    }
    if (setjmp(bail)) {
        fflush(stdout);
        failure->message = fault_message;
        return -1;
    }
    int main_index = -1;
    for (int i = 0; i < nfuncs; i++) {
        if (strcmp(funcs[i].name, "main") == 0) {
            main_index = i;
        }
    }
    if (main_index < 0) {
        fault("no 'main' function in the program", NULL);
    }
    Value ignored = int_value(0);
    call_function(main_index, NULL, 0, &ignored);
    fflush(stdout);
    return 0;
}

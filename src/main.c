#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

static const char *out_dir = "build";
static int optimize;

static const char *USAGE = "usage: citu [-h] [-o OUT] [-O] {lex,parse,check,gen,build,run,exec} file\n";

static char *stem(const char *path)
{
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    const char *dot = strrchr(base, '.');
    size_t n = (dot && dot != base) ? (size_t)(dot - base) : strlen(base);
    return xstrndup(base, n);
}

static char *target(const char *path, const char *ext)
{
    make_dirs(out_dir);
    size_t n = strlen(out_dir);
    return xsprintf("%s%s%s%s", out_dir, (n > 0 && out_dir[n - 1] == '/') ? "" : "/", stem(path), ext);
}

static void note(const char *path)
{
    fprintf(stderr, "wrote %s\n", path);
}

static int report(const ErrorList *errors, const char *filename)
{
    for (int i = 0; i < errors->count; i++) {
        error_print(&errors->items[i], filename);
    }
    return 1;
}

static int cannot(const char *problem)
{
    fprintf(stderr, "citu: %s\n", problem);
    return 1;
}

static int do_lex(const char *path, char **out)
{
    char *source = read_file(path);
    if (!source) {
        return cannot(xsprintf("cannot read '%s'", path));
    }
    TokenList tokens = {0};
    ErrorList errors = {0};
    lex(source, &tokens, &errors);
    if (errors.count) {
        return report(&errors, path);
    }
    *out = target(path, ".tok");
    if (write_tokens(&tokens, *out, path) != 0) {
        return cannot(xsprintf("cannot write '%s'", *out));
    }
    note(*out);
    return 0;
}

static int do_parse(const char *path, char **out)
{
    TokenList tokens = {0};
    char *source = NULL;
    char *problem = NULL;
    if (read_tokens(path, &tokens, &source, &problem) != 0) {
        return cannot(problem);
    }
    Error failure;
    Node *tree = parse_tokens(&tokens, source, &failure);
    if (!tree) {
        error_print(&failure, source);
        return 1;
    }
    *out = target(path, ".ast");
    if (write_ast(tree, *out) != 0) {
        return cannot(xsprintf("cannot write '%s'", *out));
    }
    note(*out);
    return 0;
}

static int do_check(const char *path, char **out)
{
    char *problem = NULL;
    Node *tree = read_ast(path, &problem);
    if (!tree) {
        return cannot(problem);
    }
    SymbolTable table;
    ErrorList errors = {0};
    analyze(tree, &table, &errors);
    if (errors.count) {
        return report(&errors, tree->text);
    }
    *out = target(path, ".sast");
    if (write_ast(tree, *out) != 0) {
        return cannot(xsprintf("cannot write '%s'", *out));
    }
    note(*out);
    char *sym_out = target(path, ".sym");
    if (table_write(&table, sym_out) != 0) {
        return cannot(xsprintf("cannot write '%s'", sym_out));
    }
    note(sym_out);
    return 0;
}

static int do_gen(const char *path, char **out)
{
    char *problem = NULL;
    Node *tree = read_ast(path, &problem);
    if (!tree) {
        return cannot(problem);
    }
    *out = target(path, optimize ? ".opt.tac" : ".tac");
    char *text = generate(tree, optimize);
    if (write_file(*out, text) != 0) {
        return cannot(xsprintf("cannot write '%s'", *out));
    }
    note(*out);
    return 0;
}

static int do_run(const char *path)
{
    Error failure;
    if (run_tac(path, &failure) != 0) {
        error_print(&failure, path);
        return 1;
    }
    return 0;
}

static int build(const char *path, char **out)
{
    char *current = NULL;
    if (do_lex(path, &current) != 0) {
        return 1;
    }
    char *next = NULL;
    if (do_parse(current, &next) != 0) {
        return 1;
    }
    if (do_check(next, &current) != 0) {
        return 1;
    }
    return do_gen(current, out);
}

int main(int argc, char **argv)
{
    const char *command = NULL;
    const char *file = NULL;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            printf("%s\nCitu compiler\n\npositional arguments:\n  {lex,parse,check,gen,build,run,exec}\n  file\n\n"
                   "options:\n  -h, --help      show this help message and exit\n"
                   "  -o, --out OUT   folder for the intermediate files\n"
                   "  -O, --opt       use code generator 2 (slightly optimized code)\n",
                   USAGE);
            return 0;
        }
        if (strcmp(arg, "-o") == 0 || strcmp(arg, "--out") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "%scitu: error: argument -o/--out: expected one argument\n", USAGE);
                return 2;
            }
            out_dir = argv[++i];
        } else if (strcmp(arg, "-O") == 0 || strcmp(arg, "--opt") == 0) {
            optimize = 1;
        } else if (!command) {
            command = arg;
        } else if (!file) {
            file = arg;
        } else {
            fprintf(stderr, "%scitu: error: unrecognized arguments: %s\n", USAGE, arg);
            return 2;
        }
    }
    const char *commands[] = {"lex", "parse", "check", "gen", "build", "run", "exec"};
    int known = 0;
    for (size_t i = 0; command && i < sizeof commands / sizeof *commands; i++) {
        if (strcmp(command, commands[i]) == 0) {
            known = 1;
        }
    }
    if (!command || !file || !known) {
        fprintf(stderr, "%scitu: error: give a command (lex, parse, check, gen, build, run or exec) and a file\n",
                USAGE);
        return 2;
    }
    char *out = NULL;
    if (strcmp(command, "lex") == 0) {
        return do_lex(file, &out);
    }
    if (strcmp(command, "parse") == 0) {
        return do_parse(file, &out);
    }
    if (strcmp(command, "check") == 0) {
        return do_check(file, &out);
    }
    if (strcmp(command, "gen") == 0) {
        return do_gen(file, &out);
    }
    if (strcmp(command, "build") == 0) {
        return build(file, &out);
    }
    if (strcmp(command, "run") == 0) {
        return do_run(file);
    }
    if (build(file, &out) != 0) {
        return 1;
    }
    return do_run(out);
}

#ifndef CITU_H
#define CITU_H

#include <stddef.h>

#define VEC_PUSH(arr, count, cap, item)                                        \
    do {                                                                       \
        if ((count) == (cap)) {                                                \
            (cap) = (cap) ? (cap) * 2 : 8;                                     \
            (arr) = xrealloc((arr), (size_t)(cap) * sizeof(*(arr)));           \
        }                                                                      \
        (arr)[(count)++] = (item);                                             \
    } while (0)

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Str;

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
char *xsprintf(const char *fmt, ...);
void str_init(Str *s);
void str_add(Str *s, const char *text);
void str_addn(Str *s, const char *text, size_t n);
void str_addc(Str *s, char c);
void str_addf(Str *s, const char *fmt, ...);
char *read_file(const char *path);
int write_file(const char *path, const char *text);
int make_dirs(const char *path);
char *double_repr(double v);

typedef struct {
    const char *stage;
    char *message;
    int line;
    int col;
} Error;

typedef struct {
    Error *items;
    int count;
    int cap;
} ErrorList;

void error_add(ErrorList *list, const char *stage, int line, int col, const char *fmt, ...);
void error_print(const Error *e, const char *filename);

#define TOKEN_TABLE(X)                                                         \
    X(T_EOF, "EOF", NULL)                                                      \
    X(T_ID, "ID", NULL)                                                        \
    X(T_INT_LIT, "INT_LIT", NULL)                                              \
    X(T_FLOAT_LIT, "FLOAT_LIT", NULL)                                          \
    X(T_STRING_LIT, "STRING_LIT", NULL)                                        \
    X(T_INT, "INT", "int")                                                     \
    X(T_FLOAT, "FLOAT", "float")                                               \
    X(T_VOID, "VOID", "void")                                                  \
    X(T_KAAM, "KAAM", "kaam")                                                  \
    X(T_AGAR, "AGAR", "agar")                                                  \
    X(T_MAGAR, "MAGAR", "magar")                                               \
    X(T_JABTAK, "JABTAK", "jabtak")                                            \
    X(T_KELIYE, "KELIYE", "keliye")                                            \
    X(T_WAPSI, "WAPSI", "wapsi")                                               \
    X(T_TORO, "TORO", "toro")                                                  \
    X(T_LAGERHO, "LAGERHO", "lagerho")                                         \
    X(T_LAGADO, "LAGADO", "lagado")                                            \
    X(T_PRINTF, "PRINTF", "printf")                                            \
    X(T_PLUS, "PLUS", "+")                                                     \
    X(T_MINUS, "MINUS", "-")                                                   \
    X(T_STAR, "STAR", "*")                                                     \
    X(T_SLASH, "SLASH", "/")                                                   \
    X(T_PERCENT, "PERCENT", "%")                                               \
    X(T_LT, "LT", "<")                                                         \
    X(T_GT, "GT", ">")                                                         \
    X(T_NOT, "NOT", "!")                                                       \
    X(T_LPAREN, "LPAREN", "(")                                                 \
    X(T_RPAREN, "RPAREN", ")")                                                 \
    X(T_LBRACE, "LBRACE", "{")                                                 \
    X(T_RBRACE, "RBRACE", "}")                                                 \
    X(T_COMMA, "COMMA", ",")                                                   \
    X(T_SEMI, "SEMI", ";")                                                     \
    X(T_EQ, "EQ", "==")                                                        \
    X(T_NE, "NE", "!=")                                                        \
    X(T_LE, "LE", "<=")                                                        \
    X(T_GE, "GE", ">=")                                                        \
    X(T_AND, "AND", "&&")                                                      \
    X(T_OR, "OR", "||")                                                        \
    X(T_INC, "INC", "++")                                                      \
    X(T_DEC, "DEC", "--")                                                      \
    X(T_PLUS_ASSIGN, "PLUS_ASSIGN", "+=")                                      \
    X(T_MINUS_ASSIGN, "MINUS_ASSIGN", "-=")                                    \
    X(T_STAR_ASSIGN, "STAR_ASSIGN", "*=")                                      \
    X(T_SLASH_ASSIGN, "SLASH_ASSIGN", "/=")

typedef enum {
#define X(id, name, text) id,
    TOKEN_TABLE(X)
#undef X
    T_COUNT
} TokenType;

typedef struct {
    TokenType type;
    char *lexeme;
    int line;
    int col;
} Token;

typedef struct {
    Token *items;
    int count;
    int cap;
} TokenList;

const char *token_name(TokenType t);
const char *token_spelling(TokenType t);
char *token_display(TokenType t);
TokenType token_from_name(const char *name);
void tokens_add(TokenList *list, TokenType type, const char *lexeme, int line, int col);
void lex(const char *source, TokenList *tokens, ErrorList *errors);
char *decode_string(const char *lexeme);
int write_tokens(const TokenList *tokens, const char *path, const char *source_name);
int read_tokens(const char *path, TokenList *tokens, char **source_name, char **problem);

#define KIND_TABLE(X)                                                          \
    X(Program) X(Function) X(Param) X(Block) X(VarDecl) X(Assign) X(Printf)    \
    X(If) X(While) X(For) X(Break) X(Continue) X(Return) X(ExprStmt)           \
    X(IntLit) X(FloatLit) X(Var) X(Unary) X(Binary) X(Call) X(Cast)

typedef enum {
#define X(name) K_##name,
    KIND_TABLE(X)
#undef X
    K_COUNT
} NodeKind;

typedef struct Node Node;

struct Node {
    NodeKind kind;
    int line;
    int col;
    char *name;
    char *text;
    char *type;
    long long ival;
    double fval;
    int sym;
    Node *a;
    Node *b;
    Node *c;
    Node *d;
    Node **list;
    int count;
    int cap;
};

const char *kind_name(NodeKind kind);
Node *node_new(NodeKind kind, int line, int col);
void node_push(Node *parent, Node *child);
int write_ast(const Node *root, const char *path);
Node *read_ast(const char *path, char **problem);

Node *parse_tokens(const TokenList *tokens, const char *source, Error *failure);

typedef struct {
    int id;
    char *name;
    const char *kind;
    const char *type;
    int scope_id;
    int line;
    char **params;
    int nparams;
} Symbol;

typedef struct {
    int id;
    int parent_id;
    char *owner;
    Symbol **syms;
    int count;
    int cap;
} Scope;

typedef struct {
    Scope **scopes;
    int nscopes;
    int cscopes;
    Symbol **all;
    int nall;
    int call;
    Scope **stack;
    int depth;
    int cstack;
} SymbolTable;

void table_init(SymbolTable *t);
Scope *table_enter(SymbolTable *t, const char *owner);
void table_exit(SymbolTable *t);
Symbol *table_lookup(const SymbolTable *t, const char *name);
Symbol *table_declare(SymbolTable *t, const char *name, const char *kind, const char *type,
                      int line, char **params, int nparams, Symbol **previous);
int table_write(const SymbolTable *t, const char *path);

void analyze(Node *program, SymbolTable *table, ErrorList *errors);

char *generate(const Node *program, int optimize);

int run_tac(const char *path, Error *failure);

#endif

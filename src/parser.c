#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "citu.h"

static const TokenList *toks;
static int pos;
static Error problem;
static jmp_buf bail;

typedef Node *(*Level)(void);

static const Token *cur(void)
{
    return &toks->items[pos];
}

static int at(TokenType t)
{
    return cur()->type == t;
}

static int at_type(void)
{
    return at(T_INT) || at(T_FLOAT);
}

static int at_assign(void)
{
    return at(T_LAGADO) || at(T_PLUS_ASSIGN) || at(T_MINUS_ASSIGN) || at(T_STAR_ASSIGN) ||
           at(T_SLASH_ASSIGN);
}

static const Token *advance(void)
{
    const Token *t = cur();
    if (t->type != T_EOF) {
        pos++;
    }
    return t;
}

static void fail(const char *expected)
{
    const Token *t = cur();
    char *found = t->type == T_EOF ? xstrdup("end of file") : xsprintf("'%s'", t->lexeme);
    problem.stage = "syntax";
    problem.message = xsprintf("expected %s but found %s", expected, found);
    problem.line = t->line;
    problem.col = t->col;
    longjmp(bail, 1);
}

static const Token *expect(TokenType type)
{
    if (!at(type)) {
        fail(token_display(type));
    }
    return advance();
}

static Node *at_token(NodeKind kind, const Token *t)
{
    return node_new(kind, t->line, t->col);
}

static Node *expr(void);
static Node *statement(void);
static Node *block(void);
static Node *simple_stmt(void);

static Node *call_rest(const Token *name_tok)
{
    expect(T_LPAREN);
    Node *call = at_token(K_Call, name_tok);
    call->name = xstrdup(name_tok->lexeme);
    if (!at(T_RPAREN)) {
        node_push(call, expr());
        while (at(T_COMMA)) {
            advance();
            node_push(call, expr());
        }
    }
    expect(T_RPAREN);
    return call;
}

static Node *binary_level(Level next, const TokenType *ops)
{
    Node *left = next();
    for (;;) {
        int match = 0;
        for (const TokenType *o = ops; *o != T_COUNT; o++) {
            if (at(*o)) {
                match = 1;
            }
        }
        if (!match) {
            return left;
        }
        const Token *op = advance();
        Node *right = next();
        Node *node = at_token(K_Binary, op);
        node->text = xstrdup(op->lexeme);
        node->a = left;
        node->b = right;
        left = node;
    }
}

static Node *primary(void)
{
    const Token *tok = cur();
    if (at(T_INT_LIT)) {
        advance();
        Node *n = at_token(K_IntLit, tok);
        n->ival = strtoll(tok->lexeme, NULL, 10);
        return n;
    }
    if (at(T_FLOAT_LIT)) {
        advance();
        Node *n = at_token(K_FloatLit, tok);
        n->fval = strtod(tok->lexeme, NULL);
        return n;
    }
    if (at(T_ID)) {
        advance();
        if (at(T_LPAREN)) {
            return call_rest(tok);
        }
        Node *n = at_token(K_Var, tok);
        n->name = xstrdup(tok->lexeme);
        return n;
    }
    if (at(T_LPAREN)) {
        advance();
        Node *inner = expr();
        expect(T_RPAREN);
        return inner;
    }
    fail("an expression");
    return NULL;
}

static Node *unary(void)
{
    if (at(T_MINUS) || at(T_NOT)) {
        const Token *op = advance();
        Node *n = at_token(K_Unary, op);
        n->text = xstrdup(op->lexeme);
        n->a = unary();
        return n;
    }
    return primary();
}

static const TokenType MUL_OPS[] = {T_STAR, T_SLASH, T_PERCENT, T_COUNT};
static const TokenType ADD_OPS[] = {T_PLUS, T_MINUS, T_COUNT};
static const TokenType REL_OPS[] = {T_LT, T_LE, T_GT, T_GE, T_COUNT};
static const TokenType EQ_OPS[] = {T_EQ, T_NE, T_COUNT};
static const TokenType AND_OPS[] = {T_AND, T_COUNT};
static const TokenType OR_OPS[] = {T_OR, T_COUNT};

static Node *mul_expr(void)
{
    return binary_level(unary, MUL_OPS);
}

static Node *add_expr(void)
{
    return binary_level(mul_expr, ADD_OPS);
}

static Node *rel_expr(void)
{
    return binary_level(add_expr, REL_OPS);
}

static Node *eq_expr(void)
{
    return binary_level(rel_expr, EQ_OPS);
}

static Node *and_expr(void)
{
    return binary_level(eq_expr, AND_OPS);
}

static Node *expr(void)
{
    return binary_level(and_expr, OR_OPS);
}

static Node *var_decl(void)
{
    const Token *type_tok = advance();
    const Token *name = expect(T_ID);
    Node *n = at_token(K_VarDecl, type_tok);
    n->text = xstrdup(type_tok->lexeme);
    n->name = xstrdup(name->lexeme);
    if (at(T_LAGADO)) {
        advance();
        n->a = expr();
    }
    return n;
}

static Node *simple_stmt(void)
{
    const Token *name_tok = advance();
    if (at_assign()) {
        const Token *op_tok = advance();
        Node *value = expr();
        if (op_tok->type != T_LAGADO) {
            Node *target = at_token(K_Var, name_tok);
            target->name = xstrdup(name_tok->lexeme);
            Node *bin = at_token(K_Binary, op_tok);
            const char *spelling = token_spelling(op_tok->type);
            bin->text = xstrndup(spelling, 1);
            bin->a = target;
            bin->b = value;
            value = bin;
        }
        Node *assign = at_token(K_Assign, name_tok);
        assign->name = xstrdup(name_tok->lexeme);
        assign->a = value;
        return assign;
    }
    if (at(T_INC) || at(T_DEC)) {
        const Token *op_tok = advance();
        Node *target = at_token(K_Var, name_tok);
        target->name = xstrdup(name_tok->lexeme);
        Node *one = at_token(K_IntLit, op_tok);
        one->ival = 1;
        Node *bin = at_token(K_Binary, op_tok);
        bin->text = xstrdup(op_tok->type == T_INC ? "+" : "-");
        bin->a = target;
        bin->b = one;
        Node *assign = at_token(K_Assign, name_tok);
        assign->name = xstrdup(name_tok->lexeme);
        assign->a = bin;
        return assign;
    }
    if (at(T_LPAREN)) {
        Node *call = call_rest(name_tok);
        Node *stmt = at_token(K_ExprStmt, name_tok);
        stmt->a = call;
        return stmt;
    }
    fail("'lagado', '++', '--' or '('");
    return NULL;
}

static Node *if_stmt(void)
{
    const Token *kw = expect(T_AGAR);
    expect(T_LPAREN);
    Node *n = at_token(K_If, kw);
    n->a = expr();
    expect(T_RPAREN);
    n->b = statement();
    if (at(T_MAGAR)) {
        advance();
        n->c = statement();
    }
    return n;
}

static Node *while_stmt(void)
{
    const Token *kw = expect(T_JABTAK);
    expect(T_LPAREN);
    Node *n = at_token(K_While, kw);
    n->a = expr();
    expect(T_RPAREN);
    n->b = statement();
    return n;
}

static Node *for_stmt(void)
{
    const Token *kw = expect(T_KELIYE);
    expect(T_LPAREN);
    Node *n = at_token(K_For, kw);
    if (at_type()) {
        n->a = var_decl();
    } else if (at(T_ID)) {
        n->a = simple_stmt();
    }
    expect(T_SEMI);
    if (!at(T_SEMI)) {
        n->b = expr();
    }
    expect(T_SEMI);
    if (at(T_ID)) {
        n->c = simple_stmt();
    }
    expect(T_RPAREN);
    n->d = statement();
    return n;
}

static Node *return_stmt(void)
{
    const Token *kw = expect(T_WAPSI);
    Node *n = at_token(K_Return, kw);
    if (!at(T_SEMI)) {
        n->a = expr();
    }
    expect(T_SEMI);
    return n;
}

static Node *printf_stmt(void)
{
    const Token *kw = expect(T_PRINTF);
    expect(T_LPAREN);
    const Token *fmt = expect(T_STRING_LIT);
    Node *n = at_token(K_Printf, kw);
    n->text = decode_string(fmt->lexeme);
    while (at(T_COMMA)) {
        advance();
        node_push(n, expr());
    }
    expect(T_RPAREN);
    expect(T_SEMI);
    return n;
}

static Node *statement(void)
{
    if (at(T_LBRACE)) {
        return block();
    }
    if (at(T_AGAR)) {
        return if_stmt();
    }
    if (at(T_JABTAK)) {
        return while_stmt();
    }
    if (at(T_KELIYE)) {
        return for_stmt();
    }
    if (at(T_WAPSI)) {
        return return_stmt();
    }
    if (at(T_TORO) || at(T_LAGERHO)) {
        const Token *tok = advance();
        expect(T_SEMI);
        return at_token(tok->type == T_TORO ? K_Break : K_Continue, tok);
    }
    if (at(T_PRINTF)) {
        return printf_stmt();
    }
    if (at(T_ID)) {
        Node *n = simple_stmt();
        expect(T_SEMI);
        return n;
    }
    fail("a statement");
    return NULL;
}

static Node *block_item(void)
{
    if (at_type()) {
        Node *n = var_decl();
        expect(T_SEMI);
        return n;
    }
    return statement();
}

static Node *block(void)
{
    const Token *start = expect(T_LBRACE);
    Node *n = at_token(K_Block, start);
    while (!at(T_RBRACE)) {
        if (at(T_EOF)) {
            fail("'}'");
        }
        node_push(n, block_item());
    }
    expect(T_RBRACE);
    return n;
}

static Node *param(void)
{
    if (!at_type()) {
        fail("a parameter type (int or float)");
    }
    const Token *type_tok = advance();
    const Token *name = expect(T_ID);
    Node *n = at_token(K_Param, type_tok);
    n->name = xstrdup(name->lexeme);
    n->text = xstrdup(type_tok->lexeme);
    return n;
}

static Node *function(void)
{
    if (!at_type() && !at(T_VOID)) {
        fail("a return type (int, float or void)");
    }
    const Token *type_tok = advance();
    expect(T_KAAM);
    const Token *name = expect(T_ID);
    expect(T_LPAREN);
    Node *fn = at_token(K_Function, type_tok);
    fn->name = xstrdup(name->lexeme);
    fn->text = xstrdup(type_tok->lexeme);
    if (at(T_VOID)) {
        advance();
    } else if (!at(T_RPAREN)) {
        node_push(fn, param());
        while (at(T_COMMA)) {
            advance();
            node_push(fn, param());
        }
    }
    expect(T_RPAREN);
    fn->a = block();
    return fn;
}

Node *parse_tokens(const TokenList *tokens, const char *source, Error *failure)
{
    toks = tokens;
    pos = 0;
    if (setjmp(bail)) {
        *failure = problem;
        return NULL;
    }
    const Token *first = cur();
    Node *program = at_token(K_Program, first);
    program->text = xstrdup(source);
    while (!at(T_EOF)) {
        node_push(program, function());
    }
    return program;
}

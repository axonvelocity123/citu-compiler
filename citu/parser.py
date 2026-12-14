from .ast_nodes import Node
from .errors import CituError
from .lexer import decode_string
from .tokens import DISPLAY, TYPE_TOKENS, ASSIGN_TOKENS, COMPOUND_OPS


class Parser:
    def __init__(self, tokens, source=''):
        self.tokens = tokens
        self.source = source
        self.pos = 0

    @property
    def cur(self):
        return self.tokens[self.pos]

    def at(self, *types):
        return self.cur.type in types

    def advance(self):
        tok = self.cur
        if tok.type != 'EOF':
            self.pos += 1
        return tok

    def fail(self, expected):
        tok = self.cur
        if tok.type == 'EOF':
            found = 'end of file'
        else:
            found = f"'{tok.lexeme}'"
        raise CituError('syntax', f"expected {expected} but found {found}", tok.line, tok.col)

    def expect(self, type_):
        if self.cur.type != type_:
            self.fail(DISPLAY[type_])
        return self.advance()

    def parse(self):
        first = self.cur
        functions = []
        while not self.at('EOF'):
            functions.append(self.function())
        return Node('Program', first.line, first.col, source=self.source, functions=functions)

    def function(self):
        if not self.at('INT', 'FLOAT', 'VOID'):
            self.fail("a return type (int, float or void)")
        type_tok = self.advance()
        name = self.expect('ID').lexeme
        self.expect('LPAREN')
        params = self.params()
        self.expect('RPAREN')
        body = self.block()
        return Node('Function', type_tok.line, type_tok.col, name=name, ret_type=type_tok.lexeme,
                    params=params, body=body)

    def params(self):
        if self.at('RPAREN'):
            return []
        if self.at('VOID'):
            self.advance()
            return []
        params = [self.param()]
        while self.at('COMMA'):
            self.advance()
            params.append(self.param())
        return params

    def param(self):
        if not self.at(*TYPE_TOKENS):
            self.fail("a parameter type (int or float)")
        type_tok = self.advance()
        name = self.expect('ID').lexeme
        return Node('Param', type_tok.line, type_tok.col, name=name, var_type=type_tok.lexeme)

    def block(self):
        start = self.expect('LBRACE')
        body = []
        while not self.at('RBRACE'):
            if self.at('EOF'):
                self.fail("'}'")
            body.append(self.block_item())
        self.expect('RBRACE')
        return Node('Block', start.line, start.col, body=body)

    def block_item(self):
        if self.at(*TYPE_TOKENS):
            node = self.var_decl()
            self.expect('SEMI')
            return node
        return self.statement()

    def var_decl(self):
        type_tok = self.advance()
        name = self.expect('ID').lexeme
        init = None
        if self.at('ASSIGN'):
            self.advance()
            init = self.expr()
        return Node('VarDecl', type_tok.line, type_tok.col, var_type=type_tok.lexeme,
                    name=name, init=init)

    def statement(self):
        if self.at('LBRACE'):
            return self.block()
        if self.at('AGAR'):
            return self.if_stmt()
        if self.at('JABTAK'):
            return self.while_stmt()
        if self.at('FOR'):
            return self.for_stmt()
        if self.at('RETURN'):
            return self.return_stmt()
        if self.at('BREAK', 'CONTINUE'):
            tok = self.advance()
            self.expect('SEMI')
            return Node(tok.lexeme.capitalize(), tok.line, tok.col)
        if self.at('PRINTF'):
            return self.printf_stmt()
        if self.at('ID'):
            node = self.simple_stmt()
            self.expect('SEMI')
            return node
        self.fail("a statement")

    def simple_stmt(self):
        name_tok = self.advance()
        if self.at(*ASSIGN_TOKENS):
            op_tok = self.advance()
            value = self.expr()
            if op_tok.type != 'ASSIGN':
                target = Node('Var', name_tok.line, name_tok.col, name=name_tok.lexeme)
                value = Node('Binary', op_tok.line, op_tok.col, op=COMPOUND_OPS[op_tok.type],
                             left=target, right=value)
            return Node('Assign', name_tok.line, name_tok.col, name=name_tok.lexeme, value=value)
        if self.at('INC', 'DEC'):
            op_tok = self.advance()
            target = Node('Var', name_tok.line, name_tok.col, name=name_tok.lexeme)
            one = Node('IntLit', op_tok.line, op_tok.col, value=1)
            op = '+' if op_tok.type == 'INC' else '-'
            value = Node('Binary', op_tok.line, op_tok.col, op=op, left=target, right=one)
            return Node('Assign', name_tok.line, name_tok.col, name=name_tok.lexeme, value=value)
        if self.at('LPAREN'):
            call = self.call_rest(name_tok)
            return Node('ExprStmt', name_tok.line, name_tok.col, expr=call)
        self.fail("'=', '++', '--' or '('")

    def if_stmt(self):
        kw = self.expect('AGAR')
        self.expect('LPAREN')
        cond = self.expr()
        self.expect('RPAREN')
        then = self.statement()
        orelse = None
        if self.at('MAGAR'):
            self.advance()
            orelse = self.statement()
        return Node('If', kw.line, kw.col, cond=cond, then=then, orelse=orelse)

    def while_stmt(self):
        kw = self.expect('JABTAK')
        self.expect('LPAREN')
        cond = self.expr()
        self.expect('RPAREN')
        body = self.statement()
        return Node('While', kw.line, kw.col, cond=cond, body=body)

    def for_stmt(self):
        kw = self.expect('FOR')
        self.expect('LPAREN')
        init = None
        if self.at(*TYPE_TOKENS):
            init = self.var_decl()
        elif self.at('ID'):
            init = self.simple_stmt()
        self.expect('SEMI')
        cond = None
        if not self.at('SEMI'):
            cond = self.expr()
        self.expect('SEMI')
        update = None
        if self.at('ID'):
            update = self.simple_stmt()
        self.expect('RPAREN')
        body = self.statement()
        return Node('For', kw.line, kw.col, init=init, cond=cond, update=update, body=body)

    def return_stmt(self):
        kw = self.expect('RETURN')
        value = None
        if not self.at('SEMI'):
            value = self.expr()
        self.expect('SEMI')
        return Node('Return', kw.line, kw.col, value=value)

    def printf_stmt(self):
        kw = self.expect('PRINTF')
        self.expect('LPAREN')
        fmt = self.expect('STRING_LIT')
        args = []
        while self.at('COMMA'):
            self.advance()
            args.append(self.expr())
        self.expect('RPAREN')
        self.expect('SEMI')
        return Node('Printf', kw.line, kw.col, format=decode_string(fmt.lexeme), args=args)

    def call_rest(self, name_tok):
        self.expect('LPAREN')
        args = []
        if not self.at('RPAREN'):
            args.append(self.expr())
            while self.at('COMMA'):
                self.advance()
                args.append(self.expr())
        self.expect('RPAREN')
        return Node('Call', name_tok.line, name_tok.col, name=name_tok.lexeme, args=args)

    def binary_level(self, next_level, op_types):
        left = next_level()
        while self.at(*op_types):
            op = self.advance()
            right = next_level()
            left = Node('Binary', op.line, op.col, op=op.lexeme, left=left, right=right)
        return left

    def expr(self):
        return self.binary_level(self.and_expr, ('OR',))

    def and_expr(self):
        return self.binary_level(self.eq_expr, ('AND',))

    def eq_expr(self):
        return self.binary_level(self.rel_expr, ('EQ', 'NE'))

    def rel_expr(self):
        return self.binary_level(self.add_expr, ('LT', 'LE', 'GT', 'GE'))

    def add_expr(self):
        return self.binary_level(self.mul_expr, ('PLUS', 'MINUS'))

    def mul_expr(self):
        return self.binary_level(self.unary, ('STAR', 'SLASH', 'PERCENT'))

    def unary(self):
        if self.at('MINUS', 'NOT'):
            op = self.advance()
            operand = self.unary()
            return Node('Unary', op.line, op.col, op=op.lexeme, operand=operand)
        return self.primary()

    def primary(self):
        tok = self.cur
        if self.at('INT_LIT'):
            self.advance()
            return Node('IntLit', tok.line, tok.col, value=int(tok.lexeme))
        if self.at('FLOAT_LIT'):
            self.advance()
            return Node('FloatLit', tok.line, tok.col, value=float(tok.lexeme))
        if self.at('ID'):
            self.advance()
            if self.at('LPAREN'):
                return self.call_rest(tok)
            return Node('Var', tok.line, tok.col, name=tok.lexeme)
        if self.at('LPAREN'):
            self.advance()
            inner = self.expr()
            self.expect('RPAREN')
            return inner
        self.fail("an expression")


def parse(tokens, source=''):
    return Parser(tokens, source).parse()

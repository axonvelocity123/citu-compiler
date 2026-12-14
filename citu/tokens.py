KEYWORDS = {
    'int': 'INT',
    'float': 'FLOAT',
    'void': 'VOID',
    'agar': 'AGAR',
    'magar': 'MAGAR',
    'jabtak': 'JABTAK',
    'for': 'FOR',
    'return': 'RETURN',
    'break': 'BREAK',
    'continue': 'CONTINUE',
    'printf': 'PRINTF',
}

SYMBOLS = {
    '+': 'PLUS',
    '-': 'MINUS',
    '*': 'STAR',
    '/': 'SLASH',
    '%': 'PERCENT',
    '<': 'LT',
    '>': 'GT',
    '=': 'ASSIGN',
    '!': 'NOT',
    '(': 'LPAREN',
    ')': 'RPAREN',
    '{': 'LBRACE',
    '}': 'RBRACE',
    ',': 'COMMA',
    ';': 'SEMI',
}

DOUBLE_SYMBOLS = {
    '==': 'EQ',
    '!=': 'NE',
    '<=': 'LE',
    '>=': 'GE',
    '&&': 'AND',
    '||': 'OR',
    '++': 'INC',
    '--': 'DEC',
    '+=': 'PLUS_ASSIGN',
    '-=': 'MINUS_ASSIGN',
    '*=': 'STAR_ASSIGN',
    '/=': 'SLASH_ASSIGN',
}

DISPLAY = {
    'ID': 'an identifier',
    'INT_LIT': 'an integer',
    'FLOAT_LIT': 'a decimal number',
    'STRING_LIT': 'a string',
    'EOF': 'end of file',
}
for _word, _type in KEYWORDS.items():
    DISPLAY[_type] = f"'{_word}'"
for _sym, _type in list(SYMBOLS.items()) + list(DOUBLE_SYMBOLS.items()):
    DISPLAY[_type] = f"'{_sym}'"

TYPE_TOKENS = ('INT', 'FLOAT')
ASSIGN_TOKENS = ('ASSIGN', 'PLUS_ASSIGN', 'MINUS_ASSIGN', 'STAR_ASSIGN', 'SLASH_ASSIGN')
COMPOUND_OPS = {'PLUS_ASSIGN': '+', 'MINUS_ASSIGN': '-', 'STAR_ASSIGN': '*', 'SLASH_ASSIGN': '/'}


class Token:
    __slots__ = ('type', 'lexeme', 'line', 'col')

    def __init__(self, type_, lexeme, line, col):
        self.type = type_
        self.lexeme = lexeme
        self.line = line
        self.col = col

    def __repr__(self):
        return f"Token({self.type}, {self.lexeme!r}, {self.line}:{self.col})"

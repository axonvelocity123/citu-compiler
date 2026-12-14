from .errors import CituError
from .tokens import Token, KEYWORDS, SYMBOLS, DOUBLE_SYMBOLS

ESCAPES = {'n': '\n', 't': '\t', '"': '"', '\\': '\\'}
TOKEN_FILE_HEADER = [
    '# citu tokens v1',
    '# line\tcol\ttype\tlexeme',
]
SOURCE_PREFIX = '# source: '


def is_letter(ch):
    return ('a' <= ch <= 'z') or ('A' <= ch <= 'Z') or ch == '_'


def is_digit(ch):
    return '0' <= ch <= '9'


class Lexer:
    def __init__(self, source):
        self.src = source
        self.pos = 0
        self.line = 1
        self.col = 1
        self.tokens = []
        self.errors = []

    def peek(self, k=0):
        i = self.pos + k
        return self.src[i] if i < len(self.src) else ''

    def advance(self):
        ch = self.src[self.pos]
        self.pos += 1
        if ch == '\n':
            self.line += 1
            self.col = 1
        else:
            self.col += 1
        return ch

    def error(self, message, line, col):
        self.errors.append(CituError('lexical', message, line, col))

    def add(self, type_, lexeme, line, col):
        self.tokens.append(Token(type_, lexeme, line, col))

    def tokenize(self):
        while self.pos < len(self.src):
            ch = self.peek()
            line, col = self.line, self.col
            if ch in ' \t\r\n':
                self.advance()
            elif ch == '/' and self.peek(1) == '/':
                self.skip_line()
            elif ch == '/' and self.peek(1) == '*':
                self.block_comment(line, col)
            elif ch == '#':
                self.skip_line()
            elif is_letter(ch):
                self.word(line, col)
            elif is_digit(ch):
                self.number(line, col)
            elif ch == '"':
                self.string(line, col)
            else:
                self.symbol(line, col)
        self.add('EOF', '', self.line, self.col)
        return self.tokens, self.errors

    def skip_line(self):
        while self.pos < len(self.src) and self.peek() != '\n':
            self.advance()

    def block_comment(self, line, col):
        self.advance()
        self.advance()
        while self.pos < len(self.src):
            if self.peek() == '*' and self.peek(1) == '/':
                self.advance()
                self.advance()
                return
            self.advance()
        self.error('comment is not closed', line, col)

    def word(self, line, col):
        start = self.pos
        while is_letter(self.peek()) or is_digit(self.peek()):
            self.advance()
        text = self.src[start:self.pos]
        self.add(KEYWORDS.get(text, 'ID'), text, line, col)

    def number(self, line, col):
        start = self.pos
        while is_digit(self.peek()):
            self.advance()
        kind = 'INT_LIT'
        if self.peek() == '.' and is_digit(self.peek(1)):
            kind = 'FLOAT_LIT'
            self.advance()
            while is_digit(self.peek()):
                self.advance()
        if is_letter(self.peek()):
            while is_letter(self.peek()) or is_digit(self.peek()):
                self.advance()
            self.error(f"invalid number '{self.src[start:self.pos]}'", line, col)
            return
        self.add(kind, self.src[start:self.pos], line, col)

    def string(self, line, col):
        start = self.pos
        self.advance()
        while True:
            ch = self.peek()
            if ch == '' or ch == '\n':
                self.error('string is not closed', line, col)
                return
            if ch == '"':
                self.advance()
                break
            if ch == '\t':
                self.error("tab inside a string, use \\t instead", self.line, self.col)
                self.advance()
                continue
            if ch == '\\':
                esc_line, esc_col = self.line, self.col
                self.advance()
                nxt = self.peek()
                if nxt in ESCAPES:
                    self.advance()
                else:
                    self.error(f"unknown escape '\\{nxt}'", esc_line, esc_col)
                continue
            self.advance()
        self.add('STRING_LIT', self.src[start:self.pos], line, col)

    def symbol(self, line, col):
        two = self.peek() + self.peek(1)
        if two in DOUBLE_SYMBOLS:
            self.advance()
            self.advance()
            self.add(DOUBLE_SYMBOLS[two], two, line, col)
            return
        ch = self.advance()
        if ch in SYMBOLS:
            self.add(SYMBOLS[ch], ch, line, col)
        else:
            self.error(f"illegal character '{ch}'", line, col)


def tokenize(source):
    return Lexer(source).tokenize()


def decode_string(lexeme):
    body = lexeme[1:-1]
    out = []
    i = 0
    while i < len(body):
        if body[i] == '\\':
            out.append(ESCAPES[body[i + 1]])
            i += 2
        else:
            out.append(body[i])
            i += 1
    return ''.join(out)


def write_tokens(tokens, path, source):
    with open(path, 'w', encoding='utf-8') as f:
        for line in TOKEN_FILE_HEADER:
            f.write(line + '\n')
        f.write(SOURCE_PREFIX + source + '\n')
        for t in tokens:
            f.write(f"{t.line}\t{t.col}\t{t.type}\t{t.lexeme}\n")


def read_tokens(path):
    tokens = []
    source = path
    with open(path, encoding='utf-8') as f:
        for raw in f:
            raw = raw.rstrip('\n')
            if raw.startswith(SOURCE_PREFIX):
                source = raw[len(SOURCE_PREFIX):]
                continue
            if not raw or raw.startswith('#'):
                continue
            line, col, type_, lexeme = raw.split('\t', 3)
            tokens.append(Token(type_, lexeme, int(line), int(col)))
    return tokens, source

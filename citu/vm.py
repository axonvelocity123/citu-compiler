import sys

from .errors import CituError
from .codegen import ESCAPE_OUT

MAX_STEPS = 5_000_000
MAX_DEPTH = 400
UNESCAPE = {v[1]: k for k, v in ESCAPE_OUT.items()}
NO_DEST = ('goto', 'iffalse', 'iftrue', 'param', 'call', 'return', 'printf')


def unquote(text):
    body = text[1:-1]
    out = []
    i = 0
    while i < len(body):
        if body[i] == '\\':
            out.append(UNESCAPE[body[i + 1]])
            i += 2
        else:
            out.append(body[i])
            i += 1
    return ''.join(out)


class Function:
    def __init__(self, name, params):
        self.name = name
        self.params = params
        self.code = []
        self.labels = {}


def load(path):
    funcs = {}
    current = None
    with open(path, encoding='utf-8') as f:
        for raw in f:
            text = raw.strip()
            if not text or text.startswith('#'):
                continue
            if text.startswith('func '):
                parts = text.split()
                current = Function(parts[1], parts[2:])
                funcs[current.name] = current
            elif text == 'endfunc':
                current = None
            elif text.endswith(':') and ' ' not in text:
                current.labels[text[:-1]] = len(current.code)
            else:
                current.code.append(parse_instruction(text))
    return funcs


def parse_instruction(text):
    head = text.split(None, 1)[0]
    if head == 'printf':
        quoted, count = text.split(None, 1)[1].rsplit(None, 1)
        return ('printf', unquote(quoted), int(count))
    parts = text.split()
    if head in NO_DEST:
        return tuple(parts)
    dest, rhs = parts[0], parts[2:]
    if len(rhs) == 1:
        return ('copy', dest, rhs[0])
    if rhs[0] == 'call':
        return ('call', rhs[1], rhs[2], dest)
    if len(rhs) == 2:
        return ('unary', rhs[0], dest, rhs[1])
    return ('binary', rhs[0], dest, rhs[1], rhs[2])


class Machine:
    def __init__(self, funcs, out=None):
        self.funcs = funcs
        self.out = out or sys.stdout
        self.steps = 0
        self.depth = 0

    def run(self):
        if 'main' not in self.funcs:
            raise CituError('runtime', "no 'main' function in the program")
        self.call('main', [])

    def fault(self, message):
        raise CituError('runtime', message)

    def value(self, frame, token):
        if token in frame:
            return frame[token]
        try:
            return int(token)
        except ValueError:
            return float(token)

    def call(self, name, args):
        if name not in self.funcs:
            self.fault(f"call to unknown function '{name}'")
        self.depth += 1
        if self.depth > MAX_DEPTH:
            self.fault("too many nested calls (stack overflow)")
        func = self.funcs[name]
        frame = dict(zip(func.params, args))
        pending = []
        code = func.code
        pc = 0
        result = None
        while pc < len(code):
            self.steps += 1
            if self.steps > MAX_STEPS:
                self.fault("program ran for too long (possible infinite loop)")
            ins = code[pc]
            pc += 1
            op = ins[0]
            if op == 'copy':
                frame[ins[1]] = self.value(frame, ins[2])
            elif op == 'binary':
                frame[ins[2]] = self.binary(ins[1], self.value(frame, ins[3]), self.value(frame, ins[4]))
            elif op == 'unary':
                frame[ins[2]] = self.unary(ins[1], self.value(frame, ins[3]))
            elif op == 'goto':
                pc = func.labels[ins[1]]
            elif op == 'iffalse':
                if not self.value(frame, ins[1]):
                    pc = func.labels[ins[2]]
            elif op == 'iftrue':
                if self.value(frame, ins[1]):
                    pc = func.labels[ins[2]]
            elif op == 'param':
                pending.append(self.value(frame, ins[1]))
            elif op == 'call':
                count = int(ins[2])
                value = self.call(ins[1], pending[len(pending) - count:])
                pending = pending[:len(pending) - count]
                if len(ins) == 4:
                    frame[ins[3]] = value
            elif op == 'return':
                if len(ins) > 1:
                    result = self.value(frame, ins[1])
                break
            elif op == 'printf':
                count = ins[2]
                values = pending[len(pending) - count:] if count else []
                pending = pending[:len(pending) - count]
                self.out.write(ins[1] % tuple(values))
        self.depth -= 1
        return result

    def unary(self, op, a):
        if op == 'neg.i' or op == 'neg.f':
            return -a
        if op == 'not':
            return 0 if a else 1
        if op == 'itof':
            return float(a)
        if op == 'ftoi':
            return int(a)
        self.fault(f"unknown operation '{op}'")

    def binary(self, op, a, b):
        name, kind = op.split('.')
        if kind == 'f':
            a, b = float(a), float(b)
        if name == 'add':
            return a + b
        if name == 'sub':
            return a - b
        if name == 'mul':
            return a * b
        if name == 'div':
            if b == 0:
                self.fault("division by zero")
            if kind == 'f':
                return a / b
            q = abs(a) // abs(b)
            return q if (a >= 0) == (b >= 0) else -q
        if name == 'mod':
            if b == 0:
                self.fault("division by zero")
            q = abs(a) // abs(b)
            q = q if (a >= 0) == (b >= 0) else -q
            return a - b * q
        if name == 'eq':
            return int(a == b)
        if name == 'ne':
            return int(a != b)
        if name == 'lt':
            return int(a < b)
        if name == 'le':
            return int(a <= b)
        if name == 'gt':
            return int(a > b)
        if name == 'ge':
            return int(a >= b)
        self.fault(f"unknown operation '{op}'")


def run_file(path, out=None):
    Machine(load(path), out).run()

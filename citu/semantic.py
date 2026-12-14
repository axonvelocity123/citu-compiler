import re

from .ast_nodes import Node
from .errors import CituError
from .symbols import SymbolTable

NUMERIC = ('int', 'float')
REL_OPS = ('==', '!=', '<', '<=', '>', '>=')
LOGIC_OPS = ('&&', '||')
FORMAT_SPEC = re.compile(r'%([-0]?\d*(?:\.\d+)?)([a-zA-Z%]?)')


def describe(type_):
    if type_ == 'void':
        return 'a void value'
    return type_


def format_specs(text):
    specs = []
    for m in FORMAT_SPEC.finditer(text):
        if m.group(2) == '%' and m.group(1) == '':
            continue
        specs.append((m.group(0), m.group(2), m.group(1)))
    return specs


class Analyzer:
    def __init__(self):
        self.table = SymbolTable()
        self.errors = []
        self.func = None
        self.loop_depth = 0

    def error(self, node, message):
        self.errors.append(CituError('semantic', message, node.line, node.col))

    def analyze(self, program):
        self.declare_functions(program)
        self.check_main(program)
        for fn in program.functions:
            self.check_function(fn)
        return self.table, self.errors

    def declare_functions(self, program):
        for fn in program.functions:
            params = [p.var_type for p in fn.params]
            sym, old = self.table.declare(fn.name, 'func', fn.ret_type, fn.line, params)
            if sym is None:
                self.error(fn, f"function '{fn.name}' is already defined on line {old.line}")
            else:
                fn.sym = sym.id

    def check_main(self, program):
        sym = self.table.lookup('main')
        if sym is None:
            self.errors.append(CituError('semantic', "program has no 'main' function", 1, 1))
        elif sym.kind != 'func' or sym.type != 'int' or sym.params:
            self.errors.append(CituError('semantic',
                                         "'main' must be declared as: int main()", sym.line, 1))

    def check_function(self, fn):
        self.func = fn
        self.table.enter(fn.name)
        for p in fn.params:
            sym, old = self.table.declare(p.name, 'param', p.var_type, p.line)
            if sym is None:
                self.error(p, f"parameter '{p.name}' is repeated")
            else:
                p.sym = sym.id
        for stmt in fn.body.body:
            self.stmt(stmt)
        self.table.exit()

    def stmt(self, node):
        getattr(self, 'stmt_' + node.kind)(node)

    def stmt_Block(self, node):
        self.table.enter(f"block@{node.line}")
        for s in node.body:
            self.stmt(s)
        self.table.exit()

    def stmt_VarDecl(self, node):
        if node.init is not None:
            self.expr(node.init)
            node.init = self.coerce(node.init, node.var_type, f"initial value of '{node.name}'")
        sym, old = self.table.declare(node.name, 'var', node.var_type, node.line)
        if sym is None:
            self.error(node, f"'{node.name}' is already declared in this scope (line {old.line})")
        else:
            node.sym = sym.id

    def stmt_Assign(self, node):
        self.expr(node.value)
        sym = self.table.lookup(node.name)
        if sym is None:
            self.error(node, f"'{node.name}' is not declared")
            return
        if sym.kind == 'func':
            self.error(node, f"'{node.name}' is a function, it cannot be assigned to")
            return
        node.sym = sym.id
        node.value = self.coerce(node.value, sym.type, f"assignment to '{node.name}'")

    def stmt_Printf(self, node):
        for arg in node.args:
            self.expr(arg)
        specs = format_specs(node.format)
        for spec, letter, flags in specs:
            if letter not in ('d', 'f'):
                self.error(node, f"unsupported format '{spec}', only %d, %f and %% can be used")
                return
            if letter == 'd' and '.' in flags:
                self.error(node, f"'{spec}': a precision is only allowed with %f")
                return
        if len(specs) != len(node.args):
            self.error(node, f"printf has {len(specs)} format(s) but {len(node.args)} argument(s)")
            return
        for i, ((spec, letter, _), arg) in enumerate(zip(specs, node.args), start=1):
            want = 'int' if letter == 'd' else 'float'
            if arg.type != want and arg.type != 'error':
                self.error(arg, f"printf argument {i}: '{spec}' needs {want} but found {describe(arg.type)}")

    def stmt_If(self, node):
        self.condition(node.cond, 'agar')
        self.stmt(node.then)
        if node.orelse is not None:
            self.stmt(node.orelse)

    def stmt_While(self, node):
        self.condition(node.cond, 'jabtak')
        self.loop_depth += 1
        self.stmt(node.body)
        self.loop_depth -= 1

    def stmt_For(self, node):
        self.table.enter(f"for@{node.line}")
        if node.init is not None:
            self.stmt(node.init)
        if node.cond is not None:
            self.condition(node.cond, 'for')
        if node.update is not None:
            self.stmt(node.update)
        self.loop_depth += 1
        self.stmt(node.body)
        self.loop_depth -= 1
        self.table.exit()

    def stmt_Break(self, node):
        if self.loop_depth == 0:
            self.error(node, "'break' is not inside a loop")

    def stmt_Continue(self, node):
        if self.loop_depth == 0:
            self.error(node, "'continue' is not inside a loop")

    def stmt_Return(self, node):
        ret = self.func.ret_type
        if node.value is not None:
            self.expr(node.value)
        if ret == 'void':
            if node.value is not None:
                self.error(node, f"function '{self.func.name}' is void, it cannot return a value")
            return
        if node.value is None:
            self.error(node, f"function '{self.func.name}' must return {ret}")
            return
        node.value = self.coerce(node.value, ret, f"return value of '{self.func.name}'")

    def stmt_ExprStmt(self, node):
        self.expr(node.expr)

    def condition(self, node, word):
        t = self.expr(node)
        if t not in NUMERIC and t != 'error':
            self.error(node, f"condition of '{word}' must be a number but found {describe(t)}")

    def expr(self, node):
        t = getattr(self, 'expr_' + node.kind)(node)
        node.type = t
        return t

    def expr_IntLit(self, node):
        return 'int'

    def expr_FloatLit(self, node):
        return 'float'

    def expr_Var(self, node):
        sym = self.table.lookup(node.name)
        if sym is None:
            self.error(node, f"'{node.name}' is not declared")
            return 'error'
        if sym.kind == 'func':
            self.error(node, f"'{node.name}' is a function, call it with ()")
            return 'error'
        node.sym = sym.id
        return sym.type

    def expr_Unary(self, node):
        t = self.expr(node.operand)
        if t == 'error':
            return 'error'
        if t not in NUMERIC:
            self.error(node, f"operator '{node.op}' needs a number but found {describe(t)}")
            return 'error'
        return 'int' if node.op == '!' else t

    def expr_Binary(self, node):
        lt = self.expr(node.left)
        rt = self.expr(node.right)
        if 'error' in (lt, rt):
            return 'error'
        for t in (lt, rt):
            if t not in NUMERIC:
                self.error(node, f"operator '{node.op}' needs numbers but found {describe(t)}")
                return 'error'
        if node.op in LOGIC_OPS:
            return 'int'
        if node.op == '%':
            if lt != 'int' or rt != 'int':
                self.error(node, "operator '%' works only on int values")
                return 'error'
            return 'int'
        if lt != rt:
            if lt == 'int':
                node.left = self.cast(node.left, 'float')
            else:
                node.right = self.cast(node.right, 'float')
        if node.op in REL_OPS:
            return 'int'
        return 'float' if 'float' in (lt, rt) else 'int'

    def expr_Call(self, node):
        for arg in node.args:
            self.expr(arg)
        sym = self.table.lookup(node.name)
        if sym is None:
            self.error(node, f"function '{node.name}' is not declared")
            return 'error'
        if sym.kind != 'func':
            self.error(node, f"'{node.name}' is not a function")
            return 'error'
        node.sym = sym.id
        if len(node.args) != len(sym.params):
            self.error(node, f"'{node.name}' takes {len(sym.params)} argument(s) but got {len(node.args)}")
            return sym.type
        for i, want in enumerate(sym.params):
            node.args[i] = self.coerce(node.args[i], want, f"argument {i + 1} of '{node.name}'")
        return sym.type

    def cast(self, node, target):
        return Node('Cast', node.line, node.col, to=target, expr=node, type=target)

    def coerce(self, node, target, what):
        have = node.type
        if have == 'error' or have == target:
            return node
        if have in NUMERIC and target in NUMERIC:
            return self.cast(node, target)
        self.error(node, f"{what}: expected {target} but found {describe(have)}")
        return node


def analyze(program):
    return Analyzer().analyze(program)

TAC_FILE_HEADER = '# citu tac v1'

ARITH = {'+': 'add', '-': 'sub', '*': 'mul', '/': 'div', '%': 'mod'}
REL = {'==': 'eq', '!=': 'ne', '<': 'lt', '<=': 'le', '>': 'gt', '>=': 'ge'}
ZERO = {'int': '0', 'float': '0.0'}
ESCAPE_OUT = {'\n': '\\n', '\t': '\\t', '"': '\\"', '\\': '\\\\'}


def quote(text):
    return '"' + ''.join(ESCAPE_OUT.get(ch, ch) for ch in text) + '"'


def var_name(name, sym_id):
    return f"{name}_{sym_id}"


def suffix(type_):
    return '.i' if type_ == 'int' else '.f'


def int_div(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q


def literal(value):
    return repr(value) if isinstance(value, float) else str(value)


class CodeGen:
    def __init__(self, optimize=False):
        self.optimize = optimize
        self.lines = []
        self.temp = 0
        self.label = 0
        self.loops = []

    def new_temp(self):
        self.temp += 1
        return f"t{self.temp}"

    def new_label(self):
        self.label += 1
        return f"L{self.label}"

    def emit(self, text):
        self.lines.append('  ' + text)

    def put_label(self, name):
        self.lines.append(f"{name}:")

    def generate(self, program):
        self.lines.append(TAC_FILE_HEADER)
        self.lines.append(f"# source: {program.source}")
        self.lines.append(f"# level: {2 if self.optimize else 1}")
        for fn in program.functions:
            self.function(fn)
        return self.lines

    def function(self, fn):
        self.temp = 0
        params = ' '.join(var_name(p.name, p.sym) for p in fn.params)
        self.lines.append(f"func {fn.name} {params}".rstrip())
        for s in fn.body.body:
            self.stmt(s)
        fallback = 'return' if fn.ret_type == 'void' else f"return {ZERO[fn.ret_type]}"
        if not (self.optimize and self.lines[-1].strip().startswith('return')):
            self.emit(fallback)
        self.lines.append('endfunc')

    def stmt(self, node):
        getattr(self, 'stmt_' + node.kind)(node)

    def stmt_Block(self, node):
        for s in node.body:
            self.stmt(s)

    def stmt_VarDecl(self, node):
        target = var_name(node.name, node.sym)
        if node.init is None:
            self.emit(f"{target} = {ZERO[node.var_type]}")
        else:
            self.assign(target, node.init)

    def stmt_Assign(self, node):
        self.assign(var_name(node.name, node.sym), node.value)

    def assign(self, target, value_node):
        if self.optimize:
            operand = self.expr(value_node, dest=target)
        else:
            operand = self.expr(value_node)
        if operand != target:
            self.emit(f"{target} = {operand}")

    def stmt_Printf(self, node):
        operands = [self.expr(a) for a in node.args]
        for operand in operands:
            self.emit(f"param {operand}")
        self.emit(f"printf {quote(node.format)} {len(operands)}")

    def stmt_If(self, node):
        cond = self.expr(node.cond)
        if node.orelse is None:
            end = self.new_label()
            self.emit(f"iffalse {cond} {end}")
            self.stmt(node.then)
            self.put_label(end)
            return
        else_label = self.new_label()
        end = self.new_label()
        self.emit(f"iffalse {cond} {else_label}")
        self.stmt(node.then)
        self.emit(f"goto {end}")
        self.put_label(else_label)
        self.stmt(node.orelse)
        self.put_label(end)

    def stmt_While(self, node):
        top = self.new_label()
        end = self.new_label()
        self.put_label(top)
        cond = self.expr(node.cond)
        self.emit(f"iffalse {cond} {end}")
        self.loops.append((top, end))
        self.stmt(node.body)
        self.loops.pop()
        self.emit(f"goto {top}")
        self.put_label(end)

    def stmt_For(self, node):
        top = self.new_label()
        step = self.new_label()
        end = self.new_label()
        if node.init is not None:
            self.stmt(node.init)
        self.put_label(top)
        if node.cond is not None:
            cond = self.expr(node.cond)
            self.emit(f"iffalse {cond} {end}")
        self.loops.append((step, end))
        self.stmt(node.body)
        self.loops.pop()
        self.put_label(step)
        if node.update is not None:
            self.stmt(node.update)
        self.emit(f"goto {top}")
        self.put_label(end)

    def stmt_Break(self, node):
        self.emit(f"goto {self.loops[-1][1]}")

    def stmt_Continue(self, node):
        self.emit(f"goto {self.loops[-1][0]}")

    def stmt_Return(self, node):
        if node.value is None:
            self.emit('return')
        else:
            self.emit(f"return {self.expr(node.value)}")

    def stmt_ExprStmt(self, node):
        self.call(node.expr, want_result=False)

    def fold(self, node):
        kind = node.kind
        if kind == 'IntLit' or kind == 'FloatLit':
            return node.value
        if kind == 'Cast':
            v = self.fold(node.expr)
            if v is None:
                return None
            return float(v) if node.to == 'float' else int(v)
        if kind == 'Unary':
            v = self.fold(node.operand)
            if v is None:
                return None
            return (0 if v else 1) if node.op == '!' else -v
        if kind == 'Binary':
            a = self.fold(node.left)
            b = self.fold(node.right)
            if a is None or b is None:
                return None
            return self.fold_binary(node, a, b)
        return None

    def fold_binary(self, node, a, b):
        op = node.op
        if op == '&&':
            return 1 if (a and b) else 0
        if op == '||':
            return 1 if (a or b) else 0
        if op in REL:
            return int({'==': a == b, '!=': a != b, '<': a < b, '<=': a <= b,
                        '>': a > b, '>=': a >= b}[op])
        if op == '+':
            return a + b
        if op == '-':
            return a - b
        if op == '*':
            return a * b
        if b == 0:
            return None
        if op == '/':
            return a / b if node.type == 'float' else int_div(a, b)
        return a - b * int_div(a, b)

    def expr(self, node, dest=None):
        if self.optimize and node.kind in ('Unary', 'Binary', 'Cast'):
            value = self.fold(node)
            if value is not None:
                return literal(value)
        return getattr(self, 'expr_' + node.kind)(node, dest)

    def target(self, dest):
        return dest if dest is not None else self.new_temp()

    def expr_IntLit(self, node, dest):
        return str(node.value)

    def expr_FloatLit(self, node, dest):
        return repr(node.value)

    def expr_Var(self, node, dest):
        return var_name(node.name, node.sym)

    def expr_Cast(self, node, dest):
        operand = self.expr(node.expr)
        temp = self.target(dest)
        op = 'itof' if node.to == 'float' else 'ftoi'
        self.emit(f"{temp} = {op} {operand}")
        return temp

    def expr_Unary(self, node, dest):
        operand = self.expr(node.operand)
        temp = self.target(dest)
        if node.op == '!':
            self.emit(f"{temp} = not {operand}")
        else:
            self.emit(f"{temp} = neg{suffix(node.type)} {operand}")
        return temp

    def expr_Binary(self, node, dest):
        if node.op in ('&&', '||'):
            return self.short_circuit(node, dest)
        left = self.expr(node.left)
        right = self.expr(node.right)
        temp = self.target(dest)
        if node.op in REL:
            op = REL[node.op] + suffix(node.left.type)
        else:
            op = ARITH[node.op] + suffix(node.type)
        self.emit(f"{temp} = {op} {left} {right}")
        return temp

    def short_circuit(self, node, dest):
        result = self.target(dest)
        end = self.new_label()
        if node.op == '&&':
            fail = self.new_label()
            left = self.expr(node.left)
            self.emit(f"iffalse {left} {fail}")
            right = self.expr(node.right)
            self.emit(f"iffalse {right} {fail}")
            self.emit(f"{result} = 1")
            self.emit(f"goto {end}")
            self.put_label(fail)
            self.emit(f"{result} = 0")
        else:
            hit = self.new_label()
            left = self.expr(node.left)
            self.emit(f"iftrue {left} {hit}")
            right = self.expr(node.right)
            self.emit(f"iftrue {right} {hit}")
            self.emit(f"{result} = 0")
            self.emit(f"goto {end}")
            self.put_label(hit)
            self.emit(f"{result} = 1")
        self.put_label(end)
        return result

    def expr_Call(self, node, dest):
        return self.call(node, want_result=True, dest=dest)

    def call(self, node, want_result, dest=None):
        operands = [self.expr(a) for a in node.args]
        for operand in operands:
            self.emit(f"param {operand}")
        if want_result and node.type != 'void':
            temp = self.target(dest)
            self.emit(f"{temp} = call {node.name} {len(operands)}")
            return temp
        self.emit(f"call {node.name} {len(operands)}")
        return None


def generate(program, optimize=False):
    return CodeGen(optimize).generate(program)


def write_tac(lines, path):
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')

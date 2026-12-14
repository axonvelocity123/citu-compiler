SYM_FILE_HEADER = [
    '# citu symbol table v1',
    '# SCOPE\tid\tparent\towner',
    '# SYMBOL\tid\tscope\tname\tkind\ttype\tline\tparams',
]


class Symbol:
    def __init__(self, sid, name, kind, type_, scope_id, line, params=None):
        self.id = sid
        self.name = name
        self.kind = kind
        self.type = type_
        self.scope_id = scope_id
        self.line = line
        self.params = params


class Scope:
    def __init__(self, scope_id, parent_id, owner):
        self.id = scope_id
        self.parent_id = parent_id
        self.owner = owner
        self.symbols = {}


class SymbolTable:
    def __init__(self):
        self.scopes = []
        self.all_symbols = []
        self.stack = []
        self.enter('global')

    @property
    def current(self):
        return self.stack[-1]

    def enter(self, owner):
        parent_id = self.stack[-1].id if self.stack else None
        scope = Scope(len(self.scopes), parent_id, owner)
        self.scopes.append(scope)
        self.stack.append(scope)
        return scope

    def exit(self):
        self.stack.pop()

    def lookup(self, name):
        for scope in reversed(self.stack):
            if name in scope.symbols:
                return scope.symbols[name]
        return None

    def declare(self, name, kind, type_, line, params=None):
        scope = self.current
        if name in scope.symbols:
            return None, scope.symbols[name]
        sym = Symbol(len(self.all_symbols) + 1, name, kind, type_, scope.id, line, params)
        scope.symbols[name] = sym
        self.all_symbols.append(sym)
        return sym, None

    def dump_lines(self):
        lines = list(SYM_FILE_HEADER)
        for s in self.scopes:
            parent = '-' if s.parent_id is None else s.parent_id
            lines.append(f"SCOPE\t{s.id}\t{parent}\t{s.owner}")
        for sym in self.all_symbols:
            params = ','.join(sym.params) if sym.params else '-'
            lines.append(f"SYMBOL\t{sym.id}\t{sym.scope_id}\t{sym.name}\t{sym.kind}\t{sym.type}\t{sym.line}\t{params}")
        return lines

    def write(self, path):
        with open(path, 'w', encoding='utf-8') as f:
            f.write('\n'.join(self.dump_lines()) + '\n')

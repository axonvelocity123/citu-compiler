import json

BASE_ATTRS = ('kind', 'line', 'col', 'fields')


class Node:
    def __init__(self, kind, line, col, **fields):
        object.__setattr__(self, 'kind', kind)
        object.__setattr__(self, 'line', line)
        object.__setattr__(self, 'col', col)
        object.__setattr__(self, 'fields', dict(fields))

    def __getattr__(self, name):
        fields = object.__getattribute__(self, 'fields')
        if name in fields:
            return fields[name]
        raise AttributeError(name)

    def __setattr__(self, name, value):
        if name in BASE_ATTRS:
            object.__setattr__(self, name, value)
        else:
            self.fields[name] = value

    def has(self, name):
        return name in self.fields

    def to_dict(self):
        out = {'kind': self.kind, 'line': self.line, 'col': self.col}
        for name, value in self.fields.items():
            out[name] = encode(value)
        return out

    @staticmethod
    def from_dict(data):
        fields = {k: decode(v) for k, v in data.items() if k not in ('kind', 'line', 'col')}
        return Node(data['kind'], data['line'], data['col'], **fields)


def encode(value):
    if isinstance(value, Node):
        return value.to_dict()
    if isinstance(value, list):
        return [encode(v) for v in value]
    return value


def decode(value):
    if isinstance(value, dict):
        return Node.from_dict(value)
    if isinstance(value, list):
        return [decode(v) for v in value]
    return value


def write_ast(root, path):
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(root.to_dict(), f, indent=2, ensure_ascii=False)
        f.write('\n')


def read_ast(path):
    with open(path, encoding='utf-8') as f:
        return Node.from_dict(json.load(f))

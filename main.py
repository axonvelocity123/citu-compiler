import argparse
import os
import sys

from citu.ast_nodes import read_ast, write_ast
from citu.codegen import generate, write_tac
from citu.errors import CituError
from citu.lexer import read_tokens, tokenize, write_tokens
from citu.parser import parse
from citu.semantic import analyze
from citu.vm import run_file

sys.setrecursionlimit(10000)


def stem(path):
    return os.path.splitext(os.path.basename(path))[0]


def target(args, path, ext):
    os.makedirs(args.out, exist_ok=True)
    return os.path.join(args.out, stem(path) + ext)


def report(errors, filename):
    for err in errors:
        print(err.format(filename), file=sys.stderr)
    return 1


def note(path):
    print(f"wrote {path}", file=sys.stderr)


def do_lex(args, path):
    with open(path, encoding='utf-8') as f:
        source = f.read()
    tokens, errors = tokenize(source)
    if errors:
        return None, report(errors, path)
    out = target(args, path, '.tok')
    write_tokens(tokens, out, path)
    note(out)
    return out, 0


def do_parse(args, path):
    tokens, source = read_tokens(path)
    try:
        tree = parse(tokens, source)
    except CituError as err:
        return None, report([err], source)
    out = target(args, path, '.ast')
    write_ast(tree, out)
    note(out)
    return out, 0


def do_check(args, path):
    tree = read_ast(path)
    table, errors = analyze(tree)
    if errors:
        return None, report(errors, tree.source)
    out = target(args, path, '.sast')
    write_ast(tree, out)
    note(out)
    sym_out = target(args, path, '.sym')
    table.write(sym_out)
    note(sym_out)
    return out, 0


def do_gen(args, path):
    tree = read_ast(path)
    out = target(args, path, '.opt.tac' if args.opt else '.tac')
    write_tac(generate(tree, args.opt), out)
    note(out)
    return out, 0


def do_run(args, path):
    try:
        run_file(path)
    except CituError as err:
        return report([err], path)
    return 0


def build(args, path):
    path, code = do_lex(args, path)
    if code:
        return None, code
    path, code = do_parse(args, path)
    if code:
        return None, code
    path, code = do_check(args, path)
    if code:
        return None, code
    return do_gen(args, path)


def main():
    parser = argparse.ArgumentParser(prog='citu', description='Citu compiler')
    parser.add_argument('command', choices=['lex', 'parse', 'check', 'gen', 'build', 'run', 'exec'])
    parser.add_argument('file')
    parser.add_argument('-o', '--out', default='build', help='folder for the intermediate files')
    parser.add_argument('-O', '--opt', action='store_true',
                        help='use code generator 2 (slightly optimized code)')
    args = parser.parse_args()

    if args.command == 'lex':
        return do_lex(args, args.file)[1]
    if args.command == 'parse':
        return do_parse(args, args.file)[1]
    if args.command == 'check':
        return do_check(args, args.file)[1]
    if args.command == 'gen':
        return do_gen(args, args.file)[1]
    if args.command == 'build':
        return build(args, args.file)[1]
    if args.command == 'run':
        return do_run(args, args.file)
    tac, code = build(args, args.file)
    if code:
        return code
    return do_run(args, tac)


if __name__ == '__main__':
    sys.exit(main())

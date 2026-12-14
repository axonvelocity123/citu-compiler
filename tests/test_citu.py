import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAIN = os.path.join(ROOT, 'main.py')
EXAMPLES = os.path.join(ROOT, 'examples')


def run_citu(source_path, out_dir, optimize=False):
    cmd = [sys.executable, MAIN, 'exec', source_path, '-o', out_dir]
    if optimize:
        cmd.append('-O')
    return subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT)


def to_c(text):
    text = re.sub(r'\bmagar\b', 'else', text)
    text = re.sub(r'\bagar\b', 'if', text)
    return re.sub(r'\bjabtak\b', 'while', text)


class ExampleTests(unittest.TestCase):
    def expected(self, name):
        with open(os.path.join(EXAMPLES, name + '.expected'), encoding='utf-8') as f:
            return f.read()

    def check_example(self, name):
        with tempfile.TemporaryDirectory() as out_dir:
            result = run_citu(os.path.join('examples', name + '.citu'), out_dir)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, self.expected(name))
            for ext in ('.tok', '.ast', '.sast', '.sym', '.tac'):
                self.assertTrue(os.path.exists(os.path.join(out_dir, name + ext)))
            result = run_citu(os.path.join('examples', name + '.citu'), out_dir, optimize=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, self.expected(name))
            self.assertTrue(os.path.exists(os.path.join(out_dir, name + '.opt.tac')))

    def check_against_gcc(self, name):
        if shutil.which('gcc') is None:
            self.skipTest('gcc not installed')
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(EXAMPLES, name + '.citu'), encoding='utf-8') as f:
                c_source = to_c(f.read())
            c_file = os.path.join(tmp, name + '.c')
            with open(c_file, 'w', encoding='utf-8') as f:
                f.write(c_source)
            exe = os.path.join(tmp, name)
            subprocess.run(['gcc', '-w', '-o', exe, c_file], check=True)
            out = subprocess.run([exe], capture_output=True, text=True).stdout
            self.assertEqual(out, self.expected(name))

    def test_basics(self):
        self.check_example('basics')

    def test_loops(self):
        self.check_example('loops')

    def test_functions(self):
        self.check_example('functions')

    def test_basics_matches_gcc(self):
        self.check_against_gcc('basics')

    def test_loops_matches_gcc(self):
        self.check_against_gcc('loops')

    def test_functions_matches_gcc(self):
        self.check_against_gcc('functions')

    def test_codegen2_is_shorter(self):
        with tempfile.TemporaryDirectory() as out_dir:
            run_citu(os.path.join('examples', 'functions.citu'), out_dir)
            run_citu(os.path.join('examples', 'functions.citu'), out_dir, optimize=True)
            with open(os.path.join(out_dir, 'functions.tac')) as f:
                plain = len(f.read().split('\n'))
            with open(os.path.join(out_dir, 'functions.opt.tac')) as f:
                better = len(f.read().split('\n'))
            self.assertLess(better, plain)


class ErrorTests(unittest.TestCase):
    def compile_text(self, text, optimize=False):
        with tempfile.TemporaryDirectory() as tmp:
            src = os.path.join(tmp, 'bad.citu')
            with open(src, 'w', encoding='utf-8') as f:
                f.write(text)
            return run_citu(src, os.path.join(tmp, 'out'), optimize)

    def wrap(self, body):
        return "int main()\n{\n" + body + "\n    return 0;\n}\n"

    def test_illegal_character(self):
        result = self.compile_text(self.wrap("    int x = 3 @ 4;"))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("lexical error: illegal character '@'", result.stderr)

    def test_single_ampersand(self):
        result = self.compile_text(self.wrap("    int x = 1 & 1;"))
        self.assertIn("illegal character '&'", result.stderr)

    def test_unclosed_string(self):
        result = self.compile_text(self.wrap('    printf("abc);'))
        self.assertIn('lexical error: string is not closed', result.stderr)

    def test_unclosed_comment(self):
        result = self.compile_text("int main() { return 0; }\n/* never closed")
        self.assertIn('lexical error: comment is not closed', result.stderr)

    def test_missing_semicolon(self):
        result = self.compile_text(self.wrap("    int x = 3\n    x = 4;"))
        self.assertIn("syntax error: expected ';' but found 'x'", result.stderr)

    def test_missing_brace(self):
        result = self.compile_text("int main()\n{\n    return 0;\n")
        self.assertIn("syntax error: expected '}' but found end of file", result.stderr)

    def test_c_keywords_are_not_citu_keywords(self):
        result = self.compile_text(self.wrap("    int x = 1;\n    if (x) x = 2;"))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("syntax error", result.stderr)

    def test_undeclared_variable(self):
        result = self.compile_text(self.wrap('    printf("%d\\n", z);'))
        self.assertIn("semantic error: 'z' is not declared", result.stderr)

    def test_redeclared_variable(self):
        result = self.compile_text(self.wrap("    int x;\n    int x;"))
        self.assertIn("already declared in this scope", result.stderr)

    def test_percent_needs_int(self):
        result = self.compile_text(self.wrap("    float f = 2.5;\n    int r = 5 % f;"))
        self.assertIn("operator '%' works only on int values", result.stderr)

    def test_printf_type_mismatch(self):
        result = self.compile_text(self.wrap('    printf("%d\\n", 2.5);'))
        self.assertIn("'%d' needs int but found float", result.stderr)

    def test_printf_count_mismatch(self):
        result = self.compile_text(self.wrap('    printf("%d %d\\n", 1);'))
        self.assertIn("2 format(s) but 1 argument(s)", result.stderr)

    def test_break_outside_loop(self):
        result = self.compile_text(self.wrap("    break;"))
        self.assertIn("'break' is not inside a loop", result.stderr)

    def test_wrong_argument_count(self):
        text = "int f(int a) { return a; }\n" + self.wrap("    f(1, 2);")
        result = self.compile_text(text)
        self.assertIn("'f' takes 1 argument(s) but got 2", result.stderr)

    def test_void_value_used(self):
        text = "void f() { }\n" + self.wrap("    int x = f();")
        result = self.compile_text(text)
        self.assertIn("expected int but found a void value", result.stderr)

    def test_missing_main(self):
        result = self.compile_text("void f() { }\n")
        self.assertIn("no 'main' function", result.stderr)

    def test_division_by_zero(self):
        result = self.compile_text(self.wrap("    int z = 0;\n    int q = 5 / z;"))
        self.assertIn("runtime error: division by zero", result.stderr)

    def test_integer_division_truncates(self):
        body = '    printf("%d %d %d\\n", -7 / 2, -7 % 2, 7 / -2);'
        for opt in (False, True):
            result = self.compile_text(self.wrap(body), opt)
            self.assertEqual(result.stdout, "-3 -1 -3\n")

    def test_float_to_int_truncates_and_int_to_float_widens(self):
        body = '    int a = 9.99;\n    float b = 7;\n    printf("%d %f\\n", a, b);'
        for opt in (False, True):
            result = self.compile_text(self.wrap(body), opt)
            self.assertEqual(result.stdout, "9 7.000000\n")

    def test_dangling_else_binds_to_nearest_agar(self):
        body = ('    agar (1)\n        agar (0)\n            printf("a\\n");\n'
                '        magar\n            printf("b\\n");')
        result = self.compile_text(self.wrap(body))
        self.assertEqual(result.stdout, "b\n")

    def test_short_circuit(self):
        text = ('int boom() { printf("boom\\n"); return 1; }\n'
                + self.wrap('    int r = 0 && boom();\n    int s = 1 || boom();\n    printf("%d %d\\n", r, s);'))
        for opt in (False, True):
            result = self.compile_text(text, opt)
            self.assertEqual(result.stdout, "0 1\n")

    def test_break_and_continue_in_for(self):
        body = ('    int s = 0;\n    for (int i = 0; i < 10; i++) {\n'
                '        agar (i == 2) continue;\n        agar (i == 5) break;\n        s += i;\n    }\n'
                '    printf("%d\\n", s);')
        result = self.compile_text(self.wrap(body))
        self.assertEqual(result.stdout, "8\n")


if __name__ == '__main__':
    unittest.main()

#!/bin/sh
cd "$(dirname "$0")/.." || exit 1
make -s citu tools/ll1_check || exit 1

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
pass=0
fail=0

good() { pass=$((pass + 1)); }
bad() { echo "FAIL: $1"; fail=$((fail + 1)); }

check_example() {
    name=$1
    src=examples/$name.citu
    for opt in "" "-O"; do
        ./citu exec $opt "$src" -o "$tmp/out" > "$tmp/stdout" 2> "$tmp/stderr"
        if [ $? -ne 0 ]; then
            bad "$name $opt did not compile: $(cat "$tmp/stderr")"
        elif ! cmp -s "$tmp/stdout" "examples/$name.expected"; then
            bad "$name $opt output differs from $name.expected"
        else
            good
        fi
    done
    for ext in tok ast sast sym tac opt.tac; do
        if [ -f "$tmp/out/$name.$ext" ]; then good; else bad "$name.$ext was not written"; fi
    done
}

check_against_gcc() {
    name=$1
    if ! command -v gcc > /dev/null; then
        return
    fi
    { echo '#include <stdio.h>'
      sed -E 's/\bmagar\b/else/g; s/\bagar\b/if/g; s/\bjabtak\b/while/g; s/\btoro\b/break/g; s/\bkeliye\b/for/g; s/\bwapsi\b/return/g; s/\blagerho\b/continue/g; s/\blagado\b/=/g; s/\bkaam //g' "examples/$name.citu"
    } > "$tmp/$name.c"
    gcc -w -o "$tmp/$name.exe" "$tmp/$name.c" || { bad "gcc could not build $name"; return; }
    "$tmp/$name.exe" > "$tmp/gcc.out"
    if cmp -s "$tmp/gcc.out" "examples/$name.expected"; then good; else bad "$name differs from gcc"; fi
}

wrap() {
    printf 'int kaam main()\n{\n%s\n    wapsi 0;\n}\n' "$1"
}

expect_error() {
    name=$1
    printf '%s\n' "$2" > "$tmp/bad.citu"
    ./citu exec "$tmp/bad.citu" -o "$tmp/out" > /dev/null 2> "$tmp/stderr"
    rc=$?
    if [ $rc -ne 0 ] && grep -qF -- "$3" "$tmp/stderr"; then
        good
    else
        bad "$name (wanted: $3) (got: $(grep -v '^wrote' "$tmp/stderr" | head -1))"
    fi
}

expect_output() {
    name=$1
    printf '%s\n' "$2" > "$tmp/prog.citu"
    for opt in "" "-O"; do
        got=$(./citu exec $opt "$tmp/prog.citu" -o "$tmp/out" 2> /dev/null)
        if [ "$got" = "$3" ]; then good; else bad "$name $opt (wanted: $3) (got: $got)"; fi
    done
}

for name in basics loops functions; do
    check_example $name
    check_against_gcc $name
done

./citu exec examples/functions.citu -o "$tmp/o1" > /dev/null 2>&1
./citu exec -O examples/functions.citu -o "$tmp/o1" > /dev/null 2>&1
plain=$(wc -l < "$tmp/o1/functions.tac")
better=$(wc -l < "$tmp/o1/functions.opt.tac")
if [ "$better" -lt "$plain" ]; then good; else bad "code generator 2 is not shorter"; fi

expect_error "illegal character" "$(wrap '    int x lagado 3 @ 4;')" "lexical error: illegal character '@'"
expect_error "single ampersand" "$(wrap '    int x lagado 1 & 1;')" "illegal character '&'"
expect_error "include line" '#include <stdio.h>
int kaam main() { wapsi 0; }' "illegal character '#'"
expect_error "unclosed string" "$(wrap '    printf("abc);')" "lexical error: string is not closed"
expect_error "unclosed comment" 'int kaam main() { wapsi 0; }
/* never closed' "lexical error: comment is not closed"
expect_error "bad number" "$(wrap '    int x lagado 12abc;')" "invalid number '12abc'"
expect_error "huge number" "$(wrap '    int x lagado 99999999999999999999999;')" "is too large"
expect_error "plain equals is not citu" "$(wrap '    int x = 1;')" "illegal character '='"
expect_error "break is not a citu keyword" "$(wrap '    jabtak (1) { break; }')" "syntax error: expected 'lagado'"
expect_error "missing semicolon" "$(wrap '    int x lagado 3
    x lagado 4;')" "syntax error: expected ';' but found 'x'"
expect_error "missing brace" 'int kaam main()
{
    wapsi 0;' "syntax error: expected '}' but found end of file"
expect_error "missing kaam" 'int main() { wapsi 0; }' "syntax error: expected 'kaam' but found 'main'"
expect_error "kaam before type" 'kaam int main() { wapsi 0; }' "expected a return type (int, float or void) but found 'kaam'"
expect_error "c keywords are not citu keywords" "$(wrap '    int x lagado 1;
    if (x) x lagado 2;')" "syntax error"
expect_error "return is not a citu keyword" 'int kaam main() { return 0; }' "syntax error"
expect_error "for is not a citu keyword" "$(wrap '    for (int i lagado 0; i < 3; i++) { }')" "syntax error"
expect_error "undeclared variable" "$(wrap '    printf("%d\n", z);')" "semantic error: 'z' is not declared"
expect_error "redeclared variable" "$(wrap '    int x;
    int x;')" "already declared in this scope"
expect_error "percent needs int" "$(wrap '    float f lagado 2.5;
    int r lagado 5 % f;')" "operator '%' works only on int values"
expect_error "printf type mismatch" "$(wrap '    printf("%d\n", 2.5);')" "'%d' needs int but found float"
expect_error "printf count mismatch" "$(wrap '    printf("%d %d\n", 1);')" "2 format(s) but 1 argument(s)"
expect_error "break outside loop" "$(wrap '    toro;')" "'toro' is not inside a loop"
expect_error "wrong argument count" "int kaam f(int a) { wapsi a; }
$(wrap '    f(1, 2);')" "'f' takes 1 argument(s) but got 2"
expect_error "void value used" "void kaam f() { }
$(wrap '    int x lagado f();')" "expected int but found a void value"
expect_error "missing main" 'void kaam f() { }' "no 'main' function"
expect_error "division by zero" "$(wrap '    int z lagado 0;
    int q lagado 5 / z;')" "runtime error: division by zero"
expect_error "stack overflow" 'int kaam f(int n) { wapsi f(n + 1); }
int kaam main() { wapsi f(0); }' "too many nested calls"
expect_error "infinite loop" 'int kaam main() { jabtak (1) { } wapsi 0; }' "ran for too long"

expect_output "integer division truncates" "$(wrap '    printf("%d %d %d\n", -7 / 2, -7 % 2, 7 / -2);')" "-3 -1 -3"
expect_output "conversions" "$(wrap '    int a lagado 9.99;
    float b lagado 7;
    printf("%d %f\n", a, b);')" "9 7.000000"
expect_output "dangling else" "$(wrap '    agar (1)
        agar (0)
            printf("a\n");
        magar
            printf("b\n");')" "b"
expect_output "short circuit" "int kaam boom() { printf(\"boom\\n\"); wapsi 1; }
$(wrap '    int r lagado 0 && boom();
    int s lagado 1 || boom();
    printf("%d %d\n", r, s);')" "0 1"
expect_output "break and continue in for" "$(wrap '    int s lagado 0;
    keliye (int i lagado 0; i < 10; i++) {
        agar (i == 2) lagerho;
        agar (i == 5) toro;
        s += i;
    }
    printf("%d\n", s);')" "8"
expect_output "printf widths" "$(wrap '    printf("%5d|%-5d|%05d|%8.3f|%%\n", 42, 42, 42, 3.14159);')" "   42|42   |00042|   3.142|%"
expect_output "call before definition" 'int kaam a() { wapsi b() + 1; }
int kaam b() { wapsi 41; }
int kaam main() { printf("%d\n", a()); wapsi 0; }' "42"

if ./tools/ll1_check > "$tmp/ll1.txt"; then
    bad "ll1_check found no conflict, the dangling else should be reported"
elif grep -q "1 conflict" "$tmp/ll1.txt" && grep -q "else_part on MAGAR" "$tmp/ll1.txt"; then
    good
else
    bad "ll1_check did not report exactly the dangling else conflict"
fi

echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]

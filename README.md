# Citu compiler

Citu is the C language with Urdu keywords: `agar` is if, `magar` is else, `jabtak` is while, `toro` is break, `keliye` is for, `wapsi` is return, `lagerho` is continue, `lagado` is the assignment sign (`x lagado 5;` instead of `x = 5;`), and a function is written with the word `kaam` after its return type, like `int kaam add(int a, int b)`. Everything else (int, float, void, printf, braces, other operators) is the same as C. This is a compiler for it written in C. It needs only gcc and make.

The stages and the file each one writes:

    program.citu -> lexer -> program.tok -> parser -> program.ast
      -> semantic analyzer -> program.sast + program.sym
      -> code generator 1 -> program.tac
      -> code generator 2 (-O) -> program.opt.tac
      -> virtual machine -> output

## Build

    make

This makes the compiler `citu` and the grammar checker `tools/ll1_check`.

## Usage

    ./citu exec examples/functions.citu            compile and run
    ./citu exec examples/functions.citu -O         same, with code generator 2
    ./citu build examples/functions.citu -o out    compile only, files go to out/
    ./citu lex   examples/functions.citu -o out    run one stage at a time
    ./citu parse out/functions.tok -o out
    ./citu check out/functions.ast -o out
    ./citu gen   out/functions.sast -o out         add -O for code generator 2
    ./citu run   out/functions.tac

## Tests

    make check
    ./tools/ll1_check

The tests compile the three examples with and without -O and compare the output with the expected files. They also compile the examples with gcc (keywords changed back to if, else, while, and the include line added) and compare the output, if gcc is installed.

## Contents

- `src/` the compiler, one file for each stage (`lexer.c`, `parser.c`, `semantic.c`, `codegen.c`, `vm.c`) and `citu.h` with the shared structures
- `examples/` three sample programs with their expected output
- `output/` the intermediate files made from those programs
- `tests/` the test script
- `tools/` the grammar (`grammar.txt`) and the LL(1) checker
- `doc/` the full documentation (examples, grammar, data structures, file formats)

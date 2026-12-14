# Citu compiler

Citu is the C language with Urdu keywords: `agar` is if, `magar` is else and `jabtak` is while. Everything else (int, float, void, for, return, break, continue, printf, braces, operators) is the same as C. This is a compiler for it written in Python 3. It needs nothing besides Python.

The stages and the file each one writes:

    program.citu -> lexer -> program.tok -> parser -> program.ast
      -> semantic analyzer -> program.sast + program.sym
      -> code generator 1 -> program.tac
      -> code generator 2 (-O) -> program.opt.tac
      -> virtual machine -> output

## Usage

    python main.py exec examples/functions.citu            compile and run
    python main.py exec examples/functions.citu -O         same, with code generator 2
    python main.py build examples/functions.citu -o out    compile only, files go to out/
    python main.py lex   examples/functions.citu -o out    run one stage at a time
    python main.py parse out/functions.tok -o out
    python main.py check out/functions.ast -o out
    python main.py gen   out/functions.sast -o out         add -O for code generator 2
    python main.py run   out/functions.tac

## Tests

    python -m unittest discover -s tests
    python tools/ll1_check.py

The tests also compile the three examples with gcc (keywords changed back to if, else, while) and compare the output, if gcc is installed.

## Contents

- `examples/` three sample programs with their expected output
- `output/` the intermediate files made from those programs
- `doc/` the full documentation (examples, grammar, data structures, file formats)

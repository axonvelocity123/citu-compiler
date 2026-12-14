# Citu Compiler Documentation

Name: Zamol\
Student ID: BSCS23045\
Course: Compiler Construction, Information Technology University (ITU)\
Date: December 2026

## Contents

1. Example Programs
2. Citu Language Grammar
3. Data Structures
4. Intermediate File Formats

## About the language and the compiler

Citu is the C language with the keywords written in Urdu. The three control keywords are changed and everything else is C:

| C | Citu |
|---|---|
| if | agar |
| else | magar |
| while | jabtak |

So an else-if chain is written `magar agar`. The words `if`, `else` and `while` are not keywords in Citu. The other keywords (`int`, `float`, `void`, `for`, `return`, `break`, `continue`, `printf`) are the same as in C. Citu is a subset of C. The list of what is left out is at the end of section 2.5.

The compiler is written in Python 3 and has no outside libraries. It is split into stages, and every stage reads the file made by the stage before it and writes its own file, so each stage can be run and checked on its own.

| Phase | Stage | Module | Reads | Writes |
|---|---|---|---|---|
| 2 | Lexer | citu/lexer.py | program.citu | program.tok |
| 2 | Parser | citu/parser.py | program.tok | program.ast |
| 3 | Semantic analyzer | citu/semantic.py | program.ast | program.sast and program.sym |
| 4 part 1 | Code generator 1 (direct translation) | citu/codegen.py | program.sast | program.tac |
| 4 part 2 | Code generator 2 (slightly optimized) | citu/codegen.py with -O | program.sast | program.opt.tac |
| | Virtual machine (runs the code) | citu/vm.py | program.tac or program.opt.tac | output on the screen |

The virtual machine is there so that the generated code can be executed and checked. For all three examples the output of the compiler was compared with the output of gcc, after replacing agar, magar and jabtak by if, else and while in the source. The outputs are identical, for both code generators.

Running it (from the folder that contains main.py):

```
python main.py lex examples/basics.citu -o build
python main.py parse build/basics.tok -o build
python main.py check build/basics.ast -o build
python main.py gen build/basics.sast -o build         (code generator 1, writes basics.tac)
python main.py gen build/basics.sast -O -o build      (code generator 2, writes basics.opt.tac)
python main.py run build/basics.tac
python main.py build examples/basics.citu -o build    (lexer, parser, semantic analyzer, code generator 1)
python main.py exec examples/basics.citu -o build     (build and then run)
python main.py exec examples/basics.citu -O -o build  (same, with code generator 2)
```

Folder layout of the repository:

```
citu-compiler/
  main.py              command line driver
  citu/
    tokens.py          token types, keyword table, Token class
    lexer.py           lexical analyzer, token file reader and writer
    parser.py          recursive descent parser, builds the AST
    ast_nodes.py       Node class, AST file reader and writer
    symbols.py         Symbol, Scope and SymbolTable
    semantic.py        semantic analyzer (scopes, types, conversions)
    codegen.py         three address code generators 1 and 2
    vm.py              interpreter for the three address code
    errors.py          CituError
  examples/            the three example programs and their expected output
  output/              intermediate files made from the three examples
  tests/test_citu.py   unit tests (includes the comparison with gcc)
  tools/               grammar.txt and ll1_check.py
  doc/                 this document
```

---

## 1. Example Programs

The three programs below are in the examples folder. Each one was compiled and run with the compiler, and the output shown under it is what the program really printed. The same output is printed by gcc when the keywords are changed back to C.

### 1.1 basics.citu

This program shows variables, arithmetic, the two number types, conversions between them, comparisons, logical operators, the short forms of assignment, printf and block scope.

```
#include <stdio.h>

// basics.citu : variables, arithmetic, conversions and printf

int main()
{
    int a = 17;
    int b = 5;
    float rate = 2.5;
    int total = 0;

    printf("a = %d, b = %d\n", a, b);
    printf("a + b = %d\n", a + b);
    printf("a - b = %d\n", a - b);
    printf("a * b = %d\n", a * b);
    printf("a / b = %d\n", a / b);
    printf("a %% b = %d\n", a % b);

    total = a * b + 3;
    printf("total = %d\n", total);

    float price = a * rate;
    printf("price = %f\n", price);
    printf("price / 4 = %.2f\n", price / 4);

    int whole = price;
    printf("price stored in an int = %d\n", whole);

    int neg = -a + b * 2;
    printf("neg = %d\n", neg);

    printf("a > b gives %d\n", a > b);
    printf("a == b gives %d\n", a == b);
    printf("both true: %d\n", (a > b) && (b > 0));
    printf("either true: %d\n", (a < b) || (b > 10));
    printf("not: %d\n", !(a == b));

    total += 7;
    total -= 2;
    total *= 2;
    printf("total after updates = %d\n", total);
    total++;
    total--;
    printf("total = %d\n", total);

    int x = 1;
    {
        int x = 100;
        printf("inner x = %d\n", x);
    }
    printf("outer x = %d\n", x);

    int seconds = 60 * 60 * 24;
    printf("seconds in a day = %d\n", seconds);
    return 0;
}
```

Output:

```
a = 17, b = 5
a + b = 22
a - b = 12
a * b = 85
a / b = 3
a % b = 2
total = 88
price = 42.500000
price / 4 = 10.62
price stored in an int = 42
neg = -7
a > b gives 1
a == b gives 0
both true: 1
either true: 0
not: 1
total after updates = 186
total = 186
inner x = 100
outer x = 1
seconds in a day = 86400
```

Features shown:

- `int` is a whole number and `float` is a decimal number. Division of two int values gives an int (17 / 5 is 3) and `%` gives the remainder.
- When an int is mixed with a float the int is converted automatically (`a * rate`, `price / 4`). Storing a float in an int cuts off the decimal part (`int whole = price` gives 42).
- Comparisons give 1 for true and 0 for false. `&&`, `||` and `!` are and, or and not.
- `+=`, `-=`, `*=`, `++` and `--` are short forms of assignment.
- `printf` takes a format string with `%d` (int), `%f` (float, 6 digits after the point), `%.2f` (2 digits) and `%%` (a percent sign).
- A block between `{` and `}` has its own scope. The inner `x` hides the outer `x` only inside the block.
- `60 * 60 * 24` is a constant expression. Code generator 2 calculates it at compile time (see section 4.5).

### 1.2 loops.citu

This program shows the `jabtak` loop, the `for` loop, `agar` and `magar` decisions, an else-if chain, `break`, `continue` and nested loops.

```
#include <stdio.h>

// loops.citu : jabtak, for, agar and magar

int main()
{
    int i = 1;
    int sum = 0;
    jabtak (i <= 10)
    {
        sum = sum + i;
        i = i + 1;
    }
    printf("sum of 1 to 10 = %d\n", sum);

    printf("even or odd:\n");
    for (int n = 1; n <= 6; n++)
    {
        agar (n % 2 == 0)
        {
            printf("%d is even\n", n);
        }
        magar
        {
            printf("%d is odd\n", n);
        }
    }

    int marks = 72;
    agar (marks >= 85)
        printf("grade A\n");
    magar agar (marks >= 70)
        printf("grade B\n");
    magar agar (marks >= 50)
        printf("grade C\n");
    magar
        printf("fail\n");

    printf("primes up to 30:\n");
    for (int p = 2; p <= 30; p++)
    {
        int isprime = 1;
        for (int d = 2; d * d <= p; d++)
        {
            agar (p % d == 0)
            {
                isprime = 0;
                break;
            }
        }
        agar (isprime)
            printf("%d\n", p);
    }

    printf("odd numbers up to 10 using continue:\n");
    int k = 0;
    jabtak (k < 10)
    {
        k++;
        agar (k % 2 == 0)
            continue;
        printf("%d ", k);
    }
    printf("\n");
    return 0;
}
```

Output:

```
sum of 1 to 10 = 55
even or odd:
1 is odd
2 is even
3 is odd
4 is even
5 is odd
6 is even
grade B
primes up to 30:
2
3
5
7
11
13
17
19
23
29
odd numbers up to 10 using continue:
1 3 5 7 9 
```

Features shown:

- `jabtak (condition) statement` repeats while the condition is not zero.
- `agar (condition) statement` with an optional `magar statement` is the two way choice. `magar agar` gives an else-if chain (the marks example).
- The body of `agar`, `magar`, `jabtak` and `for` is one statement. It can be a block with braces or a single statement without braces, as in C.
- `for (init; condition; update)` can declare its loop variable (`int n = 1`). That variable exists only inside the loop.
- `break` leaves the nearest loop (prime check) and `continue` jumps to the next pass (odd numbers).
- A variable declared inside a loop body (`isprime`) is made again, and set to its starting value, on every pass.

### 1.3 functions.citu

This program shows functions with parameters, return values, recursion and a function that returns nothing.

```
#include <stdio.h>

// functions.citu : functions, parameters, return values and recursion

int add(int a, int b)
{
    return a + b;
}

int factorial(int n)
{
    agar (n <= 1)
    {
        return 1;
    }
    return n * factorial(n - 1);
}

int gcd(int a, int b)
{
    jabtak (b != 0)
    {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

int fib(int n)
{
    agar (n < 2)
        return n;
    return fib(n - 1) + fib(n - 2);
}

float average(int a, int b, int c)
{
    return (a + b + c) / 3.0;
}

void table(int n)
{
    for (int i = 1; i <= 5; i++)
    {
        printf("%d x %d = %d\n", n, i, n * i);
    }
}

int main()
{
    printf("add(4, 9) = %d\n", add(4, 9));
    printf("5! = %d\n", factorial(5));
    printf("10! = %d\n", factorial(10));
    printf("gcd(48, 18) = %d\n", gcd(48, 18));
    printf("average = %f\n", average(70, 82, 91));

    for (int k = 0; k < 10; k++)
    {
        printf("fib(%d) = %d\n", k, fib(k));
    }

    table(7);
    return 0;
}
```

Output:

```
add(4, 9) = 13
5! = 120
10! = 3628800
gcd(48, 18) = 6
average = 81.000000
fib(0) = 0
fib(1) = 1
fib(2) = 1
fib(3) = 2
fib(4) = 3
fib(5) = 5
fib(6) = 8
fib(7) = 13
fib(8) = 21
fib(9) = 34
7 x 1 = 7
7 x 2 = 14
7 x 3 = 21
7 x 4 = 28
7 x 5 = 35
```

Features shown:

- A function is written like in C: return type, name, parameters in brackets, then a block. The return type is `int`, `float` or `void`.
- `return` gives back a value. In a `void` function it is used without a value, or left out.
- `factorial` and `fib` call themselves, so recursion works.
- `average` returns a float even though its parameters are int, because `/ 3.0` makes the result a float.
- `table(7);` calls a `void` function as a statement. A call to a function that returns a value can be used inside an expression, or as a statement where the result is thrown away.
- Functions can be defined in any order and no prototypes are needed. Program execution starts at `main`.

---

## 2. Citu Language Grammar

### 2.1 Lexical rules

The source file is plain text. The lexer reads it from left to right and groups the characters into tokens.

Whitespace (space, tab, carriage return, new line) separates tokens and is otherwise ignored. There are two kinds of comment: `//` to the end of the line, and `/* ... */` which can go over several lines (an unclosed `/*` is an error). A line that starts a preprocessor directive with `#` (for example `#include <stdio.h>`) is skipped to the end of the line. Citu is case sensitive.

Basic character classes:

```
letter = "a" ... "z" | "A" ... "Z" | "_"
digit  = "0" ... "9"
```

Token patterns:

```
ID         = letter { letter | digit }        (if the text is a keyword it becomes the keyword token)
INT_LIT    = digit { digit }
FLOAT_LIT  = digit { digit } "." digit { digit }
STRING_LIT = '"' { character | escape } '"'
escape     = "\n" | "\t" | "\"" | "\\"
```

A string cannot continue onto a second line and cannot contain a real tab character (use `\t`). A number cannot be followed directly by a letter, so `12abc` is a lexical error. A decimal number needs digits on both sides of the dot, so `5.` and `.5` are not valid. A negative number is the minus operator followed by a number.

Keywords (11):

| Keyword | Token type | Same as in C |
|---|---|---|
| int | INT | int |
| float | FLOAT | float |
| void | VOID | void |
| agar | AGAR | if |
| magar | MAGAR | else |
| jabtak | JABTAK | while |
| for | FOR | for |
| return | RETURN | return |
| break | BREAK | break |
| continue | CONTINUE | continue |
| printf | PRINTF | printf |

Operators and delimiters:

| Lexeme | Token type | Lexeme | Token type |
|---|---|---|---|
| + | PLUS | == | EQ |
| - | MINUS | != | NE |
| * | STAR | < | LT |
| / | SLASH | <= | LE |
| % | PERCENT | > | GT |
| = | ASSIGN | >= | GE |
| ! | NOT | && | AND |
| ( | LPAREN | \|\| | OR |
| ) | RPAREN | ++ | INC |
| { | LBRACE | -- | DEC |
| } | RBRACE | += | PLUS_ASSIGN |
| , | COMMA | -= | MINUS_ASSIGN |
| ; | SEMI | *= | STAR_ASSIGN |
| | | /= | SLASH_ASSIGN |

The lexer always takes the longest match, so `<=` is one token and not `<` followed by `=`. At the end of the input it adds one EOF token. Any other character (for example `@`, `$`, `&` or `|` alone) is a lexical error.

### 2.2 Syntax rules (EBNF)

In this notation `{ x }` means zero or more times, `[ x ]` means optional, `|` means choice, `( )` groups, and quoted text is a token. ID, INT_LIT, FLOAT_LIT and STRING_LIT are the tokens from the lexical rules.

```
program      = { function } ;

function     = type ID "(" [ "void" | param { "," param } ] ")" block ;
type         = "int" | "float" | "void" ;
var_type     = "int" | "float" ;
param        = var_type ID ;

block        = "{" { var_decl ";" | statement } "}" ;
var_decl     = var_type ID [ "=" expr ] ;

statement    = block
             | if_stmt
             | while_stmt
             | for_stmt
             | return_stmt
             | "break" ";"
             | "continue" ";"
             | printf_stmt
             | simple_stmt ";" ;

simple_stmt  = ID ( assign_op expr | "++" | "--" | "(" [ args ] ")" ) ;
assign_op    = "=" | "+=" | "-=" | "*=" | "/=" ;

if_stmt      = "agar" "(" expr ")" statement [ "magar" statement ] ;
while_stmt   = "jabtak" "(" expr ")" statement ;
for_stmt     = "for" "(" [ var_decl | simple_stmt ] ";" [ expr ] ";" [ simple_stmt ] ")" statement ;
return_stmt  = "return" [ expr ] ";" ;
printf_stmt  = "printf" "(" STRING_LIT { "," expr } ")" ";" ;

expr         = and_expr { "||" and_expr } ;
and_expr     = eq_expr { "&&" eq_expr } ;
eq_expr      = rel_expr { ( "==" | "!=" ) rel_expr } ;
rel_expr     = add_expr { ( "<" | "<=" | ">" | ">=" ) add_expr } ;
add_expr     = mul_expr { ( "+" | "-" ) mul_expr } ;
mul_expr     = unary { ( "*" | "/" | "%" ) unary } ;
unary        = ( "-" | "!" ) unary | primary ;
primary      = INT_LIT | FLOAT_LIT | ID [ "(" [ args ] ")" ] | "(" expr ")" ;
args         = expr { "," expr } ;
```

Notes on the rules:

- The start symbol is `program`. A program is a list of functions and there are no global variables.
- A declaration (`var_decl`) is not a statement. It can appear in a block and in the first part of `for`, but it cannot be the single statement after `agar`, `magar`, `jabtak` or `for`. This is the same as in C.
- Assignment is a statement and not an expression. So `a = b = 1;` and `agar (x = 1)` are not valid.
- A statement that starts with an ID is an assignment, an increment or a function call. The parser looks at the next token to decide.
- The parser rewrites the short forms while it builds the tree: `x += e` becomes `x = x + e`, `x++` becomes `x = x + 1`, and `x--` becomes `x = x - 1`.
- `printf` is a keyword in Citu. The first thing inside the brackets must be a string literal, and a string cannot be used anywhere else.
- Dangling else: in `agar (a) agar (b) s1 magar s2` the `magar` belongs to the nearest `agar` (the one with `b`), like in C. See 2.4.

### 2.3 Operator precedence

From the highest precedence (binds first) to the lowest:

| Level | Operators | Kind |
|---|---|---|
| 1 | ( ) and function calls | grouping |
| 2 | - (negative sign) and ! | prefix |
| 3 | * / % | binary, left to right |
| 4 | + - | binary, left to right |
| 5 | < <= > >= | binary, left to right |
| 6 | == != | binary, left to right |
| 7 | && | binary, left to right, short circuit |
| 8 | \|\| | binary, left to right, short circuit |

These are the same levels and order as in C.

### 2.4 LL(1) form of the grammar

The parser is a recursive descent parser, so the grammar should be LL(1). The EBNF above was changed to plain BNF without left recursion so it could be checked. The BNF is in tools/grammar.txt and is shown here. Upper case words are tokens (from the tables in 2.1), lower case words are non-terminals, and `eps` is the empty string.

```
program       -> function_list
function_list -> function function_list | eps
function      -> type ID LPAREN params RPAREN block
type          -> INT | FLOAT | VOID
var_type      -> INT | FLOAT
params        -> VOID | param param_tail | eps
param_tail    -> COMMA param param_tail | eps
param         -> var_type ID
block         -> LBRACE item_list RBRACE
item_list     -> item item_list | eps
item          -> var_decl SEMI | statement
var_decl      -> var_type ID init_opt
init_opt      -> ASSIGN expr | eps
statement     -> block | if_stmt | while_stmt | for_stmt | return_stmt | break_stmt | continue_stmt | printf_stmt | simple_stmt SEMI
simple_stmt   -> ID simple_tail
simple_tail   -> assign_op expr | INC | DEC | LPAREN args RPAREN
assign_op     -> ASSIGN | PLUS_ASSIGN | MINUS_ASSIGN | STAR_ASSIGN | SLASH_ASSIGN
if_stmt       -> AGAR LPAREN expr RPAREN statement else_part
else_part     -> MAGAR statement | eps
while_stmt    -> JABTAK LPAREN expr RPAREN statement
for_stmt      -> FOR LPAREN for_init SEMI for_cond SEMI for_update RPAREN statement
for_init      -> var_decl | simple_stmt | eps
for_cond      -> expr | eps
for_update    -> simple_stmt | eps
return_stmt   -> RETURN return_val SEMI
return_val    -> expr | eps
break_stmt    -> BREAK SEMI
continue_stmt -> CONTINUE SEMI
printf_stmt   -> PRINTF LPAREN STRING_LIT print_args RPAREN SEMI
print_args    -> COMMA expr print_args | eps
args          -> expr expr_tail | eps
expr_tail     -> COMMA expr expr_tail | eps
expr          -> and_expr or_tail
or_tail       -> OR and_expr or_tail | eps
and_expr      -> eq_expr and_tail
and_tail      -> AND eq_expr and_tail | eps
eq_expr       -> rel_expr eq_tail
eq_tail       -> eqop rel_expr eq_tail | eps
eqop          -> EQ | NE
rel_expr      -> add_expr rel_tail
rel_tail      -> relop add_expr rel_tail | eps
relop         -> LT | LE | GT | GE
add_expr      -> mul_expr add_tail
add_tail      -> addop mul_expr add_tail | eps
addop         -> PLUS | MINUS
mul_expr      -> unary mul_tail
mul_tail      -> mulop unary mul_tail | eps
mulop         -> STAR | SLASH | PERCENT
unary         -> MINUS unary | NOT unary | primary
primary       -> INT_LIT | FLOAT_LIT | ID call_opt | LPAREN expr RPAREN
call_opt      -> LPAREN args RPAREN | eps
```

The script tools/ll1_check.py reads this file, computes FIRST and FOLLOW for every non-terminal, builds the parsing table and reports conflicts. It finds exactly one conflict:

```
else_part on MAGAR: MAGAR statement  |  eps
```

This is the dangling else problem. When the parser has read the statement of an `agar` and the next token is `magar`, the rule `else_part` could either take the `magar` or end (because an outer `agar` could own it). The grammar is ambiguous at this point, as the C grammar is. The parser always takes the `magar`, so the `magar` joins the nearest `agar`. This is the C rule, and it is the one place where the parser does not follow a pure LL(1) table. Every other decision is LL(1).

For a rule that can produce `eps` the choice is made by FOLLOW, which only works if FIRST of the other choice has nothing in common with FOLLOW. The table below shows these sets for every non-terminal that can be empty. STMT stands for the tokens that can start a statement (AGAR, BREAK, CONTINUE, FOR, ID, JABTAK, LBRACE, PRINTF, RETURN). DECL stands for INT and FLOAT. EXPR stands for the tokens that can start an expression (INT_LIT, FLOAT_LIT, ID, LPAREN, MINUS, NOT). CMP stands for EQ, NE, LT, LE, GT, GE.

| Non-terminal | FIRST (non-empty choice) | FOLLOW |
|---|---|---|
| function_list | DECL, VOID | $ |
| params | DECL, VOID | RPAREN |
| param_tail | COMMA | RPAREN |
| item_list | STMT, DECL | RBRACE |
| init_opt | ASSIGN | SEMI |
| else_part | MAGAR | STMT, DECL, MAGAR, RBRACE |
| for_init | DECL, ID | SEMI |
| for_cond | EXPR | SEMI |
| for_update | ID | RPAREN |
| return_val | EXPR | SEMI |
| print_args | COMMA | RPAREN |
| args | EXPR | RPAREN |
| expr_tail | COMMA | RPAREN |
| or_tail | OR | COMMA, RPAREN, SEMI |
| and_tail | AND | COMMA, OR, RPAREN, SEMI |
| eq_tail | EQ, NE | AND, COMMA, OR, RPAREN, SEMI |
| rel_tail | GE, GT, LE, LT | AND, COMMA, EQ, NE, OR, RPAREN, SEMI |
| add_tail | MINUS, PLUS | CMP, AND, COMMA, OR, RPAREN, SEMI |
| mul_tail | PERCENT, SLASH, STAR | CMP, AND, COMMA, MINUS, OR, PLUS, RPAREN, SEMI |
| call_opt | LPAREN | CMP, AND, COMMA, MINUS, OR, PERCENT, PLUS, RPAREN, SEMI, SLASH, STAR |

In every row the two sets are separate, except `else_part` where MAGAR is in both (the dangling else above). The other choices are decided by the first token alone: `statement` by the keyword or the token that starts it, `simple_tail` by the assignment operator, INC, DEC or LPAREN, `for_init` by DECL or ID, and `primary` by the token type.

### 2.5 Meaning rules (checked by the semantic analyzer)

Types:

- There are two number types, `int` and `float`. `void` is only used as the return type of a function.
- An int can be used where a float is expected and a float can be used where an int is expected (assignment, starting value, function argument, return value). The compiler puts in a conversion for this. Converting a float to an int cuts off the decimal part, as in C.
- `+ - * /` give a float if either side is a float, otherwise an int. `%` works only on two int values.
- Comparisons, `&&`, `||` and `!` give an int (1 or 0). Their operands can be any number. A value other than 0 counts as true.
- Conditions of `agar`, `jabtak` and `for` must be numbers.

Scope and declaration:

- All functions are declared first, so they can be called before the place where they are written. Two functions cannot have the same name.
- Parameters and the top level of a function body share one scope, so a local variable cannot have the same name as a parameter. Every block and every `for` statement gets its own scope.
- A name can be declared once in a scope. An inner scope can declare the same name again and it hides the outer one.
- A variable must be declared before it is used. In `int x = x;` the right side is looked at before `x` is declared.
- A function name cannot be used as a variable, and a variable cannot be called.
- `break` and `continue` must be inside a loop.

Functions:

- The number of arguments must match the number of parameters, and each argument is converted to the parameter type.
- A `void` function cannot return a value and its call cannot be used inside an expression. A function with a return type must use `return` with a value.
- The program must contain `int main()`. Execution starts there.

printf:

- The format string can contain `%d`, `%f`, `%%` and the C forms with a width or precision such as `%5d`, `%.2f` and `%8.3f`. Other conversions (`%s`, `%c`, ...) are errors.
- The number of arguments must match the number of `%d` and `%f` in the format, and the types must match: `%d` needs an int and `%f` needs a float.

Run time behaviour:

- A variable declared without a starting value is set to 0 (or 0.0) every time the declaration is executed. In C its value would be undefined.
- Division and remainder of int values cut towards zero (-7 / 2 is -3 and -7 % 2 is -1), like in C. Division by zero stops the program with a run time error.
- `&&` and `||` stop as soon as the answer is known, so the right side is not evaluated when the left side decides the result (like in C).
- int values have no size limit, so there is no overflow.

What is left out of C:

- types other than int, float and void (no char, double, long, unsigned), arrays, pointers, structures and global variables,
- `switch`, `do while`, `goto`, the `?:` operator and the comma operator,
- assignment inside an expression, and `++` or `--` inside an expression (they are statements),
- prototypes (not needed), and printf conversions other than `%d` and `%f`.

---

## 3. Data Structures

### 3.1 Token and the token list

The lexer (citu/lexer.py, class `Lexer`) turns the source text into a list of `Token` objects (class in citu/tokens.py). The token list is a normal Python list in the same order as the source and always ends with one EOF token.

| Field | Meaning |
|---|---|
| type | token type name, for example `ID`, `INT_LIT`, `AGAR`, `PLUS`, `EOF` |
| lexeme | the exact text from the source (an empty string for EOF) |
| line | line number, starting at 1 |
| col | column number, starting at 1 |

The keyword table `KEYWORDS` is a dictionary from keyword text to token type. After the lexer reads a word it looks it up in this table, and if it is not there the token is an `ID`. Two more dictionaries, `SYMBOLS` and `DOUBLE_SYMBOLS`, map the one and two character operators to their token types. The lexer collects lexical errors in a list and keeps going, so one run can report several of them.

The token types are the 11 keyword types (INT, FLOAT, VOID, AGAR, MAGAR, JABTAK, FOR, RETURN, BREAK, CONTINUE, PRINTF), ID, INT_LIT, FLOAT_LIT, STRING_LIT, the operator and delimiter types listed in section 2.1, and EOF.

### 3.2 Syntax tree (AST)

The parser (citu/parser.py) is a recursive descent parser with one function for each grammar rule. It builds an abstract syntax tree directly, without making a separate parse tree first. Brackets, braces, semicolons, and the chain rules of the expression grammar (`and_expr`, `add_expr` and so on) do not appear in the tree. Their effect is kept in its shape, for example `a * b + 3` gives a `+` node whose left child is the `*` node. A block keeps its braces as a `Block` node, because it makes a scope.

Every tree node is an object of one class, `Node` (citu/ast_nodes.py):

| Part | Meaning |
|---|---|
| kind | the node kind, a string such as `Binary` or `While` |
| line, col | position in the source (for a binary or unary node this is the position of the operator) |
| fields | a dictionary with the other values of the node |

The fields can be read as normal attributes (`node.left`). A field holds a string, a number, `None`, another `Node`, or a list of nodes. This is the full list of node kinds:

| Kind | Fields | Meaning |
|---|---|---|
| Program | source, functions | whole program, list of Function nodes |
| Function | name, ret_type, params, body | a function, params is a list of Param, body is a Block |
| Param | name, var_type | one parameter |
| Block | body | list of declarations and statements between the braces |
| VarDecl | var_type, name, init | declaration, init is an expression or None |
| Assign | name, value | `name = value;` (also made from `+=`, `++` and so on) |
| Printf | format, args | the format string (escapes already decoded) and the list of expressions |
| If | cond, then, orelse | then and orelse are statements, orelse can be None |
| While | cond, body | body is a statement |
| For | init, cond, update, body | init is a VarDecl, an Assign, an ExprStmt or None, cond is an expression or None, update is a statement or None |
| Break, Continue | none | the two jump statements |
| Return | value | expression or None |
| ExprStmt | expr | a Call used as a statement |
| Binary | op, left, right | op is `+ - * / % == != < <= > >= && \|\|` |
| Unary | op, operand | op is `-` or `!` |
| IntLit | value | whole number constant |
| FloatLit | value | decimal constant |
| Var | name | use of a variable |
| Call | name, args | function call |
| Cast | to, expr | conversion to `int` or `float`, added by the semantic analyzer |

The semantic analyzer changes the same tree. It adds the field `type` to every expression node (int, float or void), and the field `sym` (a symbol id, see 3.3) to Function, Param, VarDecl, Assign, Var and Call nodes. Where a value has to change type it wraps the expression in a `Cast` node.

The tree for `return a + b;` inside `add` is shown in section 4.2.

### 3.3 Symbol table

The symbol table (citu/symbols.py) is made of three classes.

`Symbol` stores one declared name:

| Field | Meaning |
|---|---|
| id | unique number, starting at 1, in order of declaration |
| name | the identifier |
| kind | `func`, `var` or `param` |
| type | the variable type, or the return type for a function |
| scope_id | id of the scope the name was declared in |
| line | line of the declaration |
| params | for a function, the list of parameter types, otherwise None |

`Scope` stores the names of one region of the program: its id, the id of its parent scope, an owner label (`global`, a function name, `block@<line>` or `for@<line>`), and a dictionary from name to `Symbol`.

`SymbolTable` keeps all of them:

- `scopes`: list of every scope that was created (the index is the scope id, 0 is the global scope).
- `all_symbols`: list of every symbol (index is id minus 1).
- `stack`: the scopes that are open right now, innermost last.

The operations are `enter(owner)` to open a new scope, `exit()` to close it, `declare(...)` to add a name to the current scope (it refuses if the name is already there and returns the old symbol so the error message can say where), and `lookup(name)` which searches the open scopes from the innermost outwards and returns the first match. This is how an inner variable hides an outer one with the same name.

For `basics.citu` the global scope holds `main`, the function scope holds a, b, rate, total, price, whole, neg, x and seconds, and the inner block holds its own x. While the inner block is open, `lookup("x")` finds the inner one (symbol 10). After the block closes it finds the outer one (symbol 9). The table is saved in the `.sym` file (see 4.4).

### 3.4 Three address code

The code generators (citu/codegen.py, class `CodeGen`) produce the intermediate code as a list of strings, one instruction per string. They keep two counters: one for temporary names (`t1`, `t2`, ..., which restarts for every function) and one for labels (`L1`, `L2`, ..., which runs through the whole program). Variables are written as the source name plus the symbol id (`sum_7`), so two variables with the same name in different scopes never clash. A stack of the open loops (continue label and break label) is used for `break` and `continue`. The instruction forms are given in section 4.5.

Code generator 1 is a direct translation: every tree node is turned into instructions in the obvious way, and every expression result goes into a new temporary. Code generator 2 is the same class with `optimize` switched on. It does three small things:

1. Constant folding: an expression that only has constants (`60 * 60 * 24`) is calculated by the compiler and written as one constant.
2. Direct destination: the result of an expression that is assigned to a variable is written straight into the variable, without a temporary and a copy.
3. The fallback `return` at the end of a function is left out when the function already ends with a `return`.

### 3.5 Structures of the virtual machine

The interpreter (citu/vm.py) reads the `.tac` file into these structures:

- `Function`: name, list of parameter names, `code` (a list of instruction tuples) and `labels` (a dictionary from label name to the index of the instruction after it).
- The functions are kept in a dictionary from name to `Function`.
- A frame is a dictionary from variable or temporary name to value. Each call of a function makes a new frame, so recursion works.
- `pending`: the list of arguments collected by `param` instructions until the next `call` or `printf`.
- Two counters, one for executed instructions (the limit is 5,000,000, to stop endless loops) and one for call depth (the limit is 400).

### 3.6 Errors

All stages report problems with the same exception class, `CituError` (citu/errors.py). It has a stage name (`lexical`, `syntax`, `semantic` or `runtime`), a message, and the line and column. The lexer and the semantic analyzer collect many errors and print them all. The parser stops at the first syntax error. An error is printed as:

```
file.citu:4:5: syntax error: expected ';' but found 'x'
```

---

## 4. Intermediate File Formats

The files are written in the folder given with `-o` (default `build`). They all use UTF-8 text. Samples of every file for the three examples are in the output folder of the repository.

```
program.citu
     |  lexer
     v
program.tok
     |  parser
     v
program.ast
     |  semantic analyzer
     v
program.sast  +  program.sym
     |  code generator 1          code generator 2 (-O)
     v                            v
program.tac                   program.opt.tac
     |  virtual machine           |  virtual machine
     v                            v
output                        output (the same)
```

### 4.1 Token file (.tok), written by the lexer

A text file with one token per line. Fields are separated by a tab character.

```
line <TAB> col <TAB> type <TAB> lexeme
```

- Lines that start with `#` are header comments. The first says `# citu tokens v1`, then the field names, then `# source: <path of the .citu file>`.
- The lexeme is the exact source text. A string keeps its quotes and its escape sequences as they were typed.
- Comments and `#include` lines are not in the file. Tokens are in source order. The last line is the EOF token, which has an empty lexeme.

Start of basics.tok:

```
# citu tokens v1
# line	col	type	lexeme
# source: examples/basics.citu
5	1	INT	int
5	5	ID	main
5	9	LPAREN	(
5	10	RPAREN	)
6	1	LBRACE	{
7	5	INT	int
7	9	ID	a
7	11	ASSIGN	=
7	13	INT_LIT	17
7	15	SEMI	;
8	5	INT	int
8	9	ID	b
8	11	ASSIGN	=
8	13	INT_LIT	5
8	14	SEMI	;
9	5	FLOAT	float
9	11	ID	rate
9	16	ASSIGN	=
9	18	FLOAT_LIT	2.5
```

### 4.2 Syntax tree file (.ast), written by the parser

A JSON file (indent of 2 spaces) with the tree. The root is a `Program` object. Every node is a JSON object with the keys `kind`, `line` and `col`, followed by the fields of that kind from the table in 3.2. A list of nodes is a JSON array and a missing part (no starting value, no else part) is `null`. The `Program` object also has `source`, the name of the .citu file.

The statement `return a + b;` in the function `add` of functions.ast:

```
{
  "kind": "Return",
  "line": 7,
  "col": 5,
  "value": {
    "kind": "Binary",
    "line": 7,
    "col": 14,
    "op": "+",
    "left": {
      "kind": "Var",
      "line": 7,
      "col": 12,
      "name": "a"
    },
    "right": {
      "kind": "Var",
      "line": 7,
      "col": 16,
      "name": "b"
    }
  }
}
```

### 4.3 Typed syntax tree file (.sast), written by the semantic analyzer

This has the same JSON layout as the .ast file. It is the same tree after semantic analysis, with these additions:

- every expression node has `"type"`,
- Function, Param, VarDecl, Assign, Var and Call nodes have `"sym"` (symbol id),
- `Cast` nodes are put in where a value has to be converted between int and float.

The line `float price = a * rate;` in basics.sast. Here `a` is int and `rate` is float, so `a` is wrapped in a Cast:

```
{
  "kind": "VarDecl",
  "line": 22,
  "col": 5,
  "var_type": "float",
  "name": "price",
  "init": {
    "kind": "Binary",
    "line": 22,
    "col": 21,
    "op": "*",
    "left": {
      "kind": "Cast",
      "line": 22,
      "col": 19,
      "to": "float",
      "expr": {
        "kind": "Var",
        "line": 22,
        "col": 19,
        "name": "a",
        "sym": 2,
        "type": "int"
      },
      "type": "float"
    },
    "right": {
      "kind": "Var",
      "line": 22,
      "col": 23,
      "name": "rate",
      "sym": 4,
      "type": "float"
    },
    "type": "float"
  },
  "sym": 6
}
```

The file is only written if there were no semantic errors.

### 4.4 Symbol table file (.sym), written by the semantic analyzer

A text file with tab separated records. Lines starting with `#` are comments (version and field names). There are two kinds of record.

```
SCOPE  <TAB> id <TAB> parent <TAB> owner
SYMBOL <TAB> id <TAB> scope <TAB> name <TAB> kind <TAB> type <TAB> line <TAB> params
```

- `parent` is the id of the enclosing scope, or `-` for the global scope.
- `owner` is `global`, the name of a function, or `block@<line>` or `for@<line>` for a block or a for statement that starts on that line.
- `kind` is `func`, `var` or `param`. `type` is the variable type, or the return type for a function.
- `params` is a comma separated list of parameter types for a function, otherwise `-`.
- All SCOPE records come first, then all SYMBOL records.

basics.sym:

```
# citu symbol table v1
# SCOPE	id	parent	owner
# SYMBOL	id	scope	name	kind	type	line	params
SCOPE	0	-	global
SCOPE	1	0	main
SCOPE	2	1	block@47
SYMBOL	1	0	main	func	int	5	-
SYMBOL	2	1	a	var	int	7	-
SYMBOL	3	1	b	var	int	8	-
SYMBOL	4	1	rate	var	float	9	-
SYMBOL	5	1	total	var	int	10	-
SYMBOL	6	1	price	var	float	22	-
SYMBOL	7	1	whole	var	int	26	-
SYMBOL	8	1	neg	var	int	29	-
SYMBOL	9	1	x	var	int	46	-
SYMBOL	10	2	x	var	int	48	-
SYMBOL	11	1	seconds	var	int	53	-
```

### 4.5 Three address code files (.tac and .opt.tac), written by the code generators

Code generator 1 writes `program.tac` and code generator 2 writes `program.opt.tac`. Both have the same format. A text file with one instruction per line. Lines starting with `#` are comments (version, the source file name, and `# level: 1` or `# level: 2` for the generator). Labels start at the beginning of the line and end with a colon, `func` and `endfunc` also start at the beginning, and all other instructions are indented by two spaces. Items on a line are separated by spaces.

A function looks like this:

```
func <name> <param> <param> ...
  <instructions>
endfunc
```

Operands are a variable (`name_id`), a temporary (`t1`, `t2`, ...), a whole number constant (`12`), or a decimal constant (`2.5`, it always has a point). A string only appears in `printf`, in double quotes, with `\n`, `\t`, `\"` and `\\` as escapes.

| Instruction | Meaning |
|---|---|
| `x = a` | copy a value |
| `x = neg.i a`, `x = neg.f a` | negative sign |
| `x = not a` | logical not, gives 1 or 0 |
| `x = itof a` | convert int to float |
| `x = ftoi a` | convert float to int (cuts off the decimals) |
| `x = add.i a b` | `add`, `sub`, `mul`, `div`, `mod` on ints (`mod` only has the `.i` form) |
| `x = add.f a b` | `add`, `sub`, `mul`, `div` on floats |
| `x = lt.i a b`, `x = lt.f a b` | `eq`, `ne`, `lt`, `le`, `gt`, `ge`, gives 1 or 0 |
| `L1:` | label |
| `goto L1` | jump to the label |
| `iffalse a L1` | jump to the label if a is 0 |
| `iftrue a L1` | jump to the label if a is not 0 |
| `param a` | put a in the argument list of the next call or printf |
| `call f n` | call f with the last n arguments, result thrown away |
| `x = call f n` | call f with the last n arguments, keep the result |
| `printf "text" n` | print the format text using the last n arguments |
| `return`, `return a` | leave the function (with a value) |
| `func name params`, `endfunc` | start and end of a function |

There is no `and` or `or` instruction. `&&` and `||` are made with `iffalse`, `iftrue`, `goto` and labels, so the right side is skipped when it is not needed. Code generator 1 puts a fallback `return` (`return`, `return 0` or `return 0.0`) at the end of every function.

The line `total = a * b + 3;` from basics.citu, first from code generator 1 (basics.tac) and then from code generator 2 (basics.opt.tac). Generator 2 writes the last addition straight into `total_5`:

```
  t6 = mul.i a_2 b_3
  t7 = add.i t6 3
  total_5 = t7
```

```
  t6 = mul.i a_2 b_3
  total_5 = add.i t6 3
```

The line `int seconds = 60 * 60 * 24;` from basics.citu. Generator 1 does the two multiplications at run time, generator 2 does them while compiling:

```
  t31 = mul.i 60 60
  t32 = mul.i t31 24
  seconds_11 = t32
```

```
  seconds_11 = 86400
```

The function `fib` from functions.tac. The last `return 0` is the fallback, and generator 2 leaves it out:

```
func fib n_14
  t1 = lt.i n_14 2
  iffalse t1 L4
  return n_14
L4:
  t2 = sub.i n_14 1
  param t2
  t3 = call fib 1
  t4 = sub.i n_14 2
  param t4
  t5 = call fib 1
  t6 = add.i t3 t5
  return t6
  return 0
endfunc
```

And the loop of `table` from functions.opt.tac, which shows how `for` is translated (the label before the update is where `continue` jumps to):

```
func table n_18
  i_19 = 1
L5:
  t1 = le.i i_19 5
  iffalse t1 L7
  t2 = mul.i n_18 i_19
  param n_18
  param i_19
  param t2
  printf "%d x %d = %d\n" 3
L6:
  i_19 = add.i i_19 1
  goto L5
L7:
  return
endfunc
```

The virtual machine starts at the function `main`. It runs the instructions of a function one by one using a program counter, and a jump sets the counter to the index stored for the label. In `fib` the call `fib(n - 1)` becomes a `param` followed by `call`, and the result is kept in a temporary before the addition.

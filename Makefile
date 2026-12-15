CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2
SRC = src/main.c src/common.c src/tokens.c src/lexer.c src/ast.c src/parser.c src/symbols.c src/semantic.c src/codegen.c src/vm.c

all: citu tools/ll1_check

citu: $(SRC) src/citu.h
	$(CC) $(CFLAGS) -o $@ $(SRC) -lm

tools/ll1_check: tools/ll1_check.c
	$(CC) $(CFLAGS) -o $@ $<

check: all
	sh tests/run_tests.sh

clean:
	rm -f citu tools/ll1_check
	rm -rf build

.PHONY: all check clean

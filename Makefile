# ----------------------------------------------------------
# YU Assembly -- CSE351 term project
# ----------------------------------------------------------

CC      = gcc
CFLAGS  = -Wall -Wno-unused-function -O2 -std=c99
FLEX    = flex
BISON   = bison

BIN     = yuasm

SRC     = ast.c unroll.c symtab.c yu_parser.tab.c lex.yy.c
HEADERS = ast.h unroll.h symtab.h yu_parser.tab.h

.PHONY: all clean test

all: $(BIN)

$(BIN): $(SRC) $(HEADERS)
	$(CC) $(CFLAGS) -o $(BIN) $(SRC)

yu_parser.tab.c yu_parser.tab.h: yu_parser.y ast.h unroll.h symtab.h
	$(BISON) -d yu_parser.y

lex.yy.c: yu_lexer.l yu_parser.tab.h ast.h
	$(FLEX) yu_lexer.l

test: $(BIN)
	@echo "=== Running valid sample programs ==="
	@for f in tests/valid*.yu; do \
	  echo; echo "----- $$f -----"; ./$(BIN) $$f; \
	done
	@echo
	@echo "=== Running invalid sample programs (errors are expected) ==="
	@for f in tests/invalid*.yu; do \
	  echo; echo "----- $$f -----"; ./$(BIN) $$f || true; \
	done

clean:
	rm -f $(BIN) yu_parser.tab.c yu_parser.tab.h lex.yy.c

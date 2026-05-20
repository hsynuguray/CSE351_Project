# CSE351 Term Project -- YU Assembly

A Flex + Bison implementation of the YU Assembly pseudo-assembly
language described in the course handout, with an AST-based
loop-unrolling optimizer.

## Build

```
make
```

Requires `flex`, `bison` and a C99 compiler. The build was tested
with the macOS defaults (`flex 2.6.4` / `bison 2.3` / `gcc`).

## Run

```
./yuasm tests/valid1.yu          # parse + unroll, print to stdout
./yuasm tests/valid1.yu -o out.s # write to file
./yuasm tests/valid1.yu --no-unroll  # parse only
```

Convenience entry point:

```
./run.sh                      # builds and runs every sample
./run.sh tests/valid1.yu      # builds and runs one file
```

Run the full test suite (3 valid + 3 invalid programs) with:

```
make test
```

## Files

| File              | Purpose                                          |
|-------------------|--------------------------------------------------|
| `BNF_Grammar.txt` | Formal BNF grammar of YU Assembly                |
| `yu_lexer.l`      | Flex lexical analyzer                            |
| `yu_parser.y`     | Bison parser + `main()`                          |
| `ast.h`/`ast.c`   | AST node definitions and pretty-printer         |
| `unroll.h`/`.c`   | Loop-unrolling pass (factor 2)                   |
| `symtab.h`/`.c`   | Symbol table -- bonus semantic label check       |
| `Makefile`        | Build / clean / test targets                     |
| `run.sh`          | Build + run helper                               |
| `tests/`          | `valid1..3.yu` and `invalid1..3.yu` samples      |
| `Report.md`       | Design and analysis report                       |

## Bonus

A symbol table validates that every branch target refers to a
declared label and that no label is declared twice. See `symtab.c`
and section 7 of `Report.md`. Disable with `--no-symcheck`.

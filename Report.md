# CSE351 Term Project Report -- YU Assembly

**Course:** CSE351 Programming Languages, Spring 2026
**Topic:** Design and implementation of *YU Assembly*, with a
loop-unrolling optimizer.

---

## 1. Overview

This project implements a small pseudo-assembly language called
**YU Assembly** in three stages that are typical of any front-end:

1.  **Lexical analysis** (Flex) -- turns the raw character stream
    into a stream of tokens such as `MOV`, `REG`, `NUM`, `COMMA`.
2.  **Syntactic analysis** (Bison/Yacc) -- consumes the token
    stream, validates that it matches the BNF grammar of YU
    Assembly, and builds a typed **Abstract Syntax Tree (AST)** in
    the process.
3.  **Optimization** -- a separate pass operates on that AST to
    perform **loop unrolling** by a factor of 2.

The final executable, `yuasm`, prints both the parsed program and
the unrolled program in a readable, line-numbered form.

A small **symbol table** is also implemented as a bonus and
validates that every branch target refers to a declared label.

---

## 2. BNF Grammar Design

The full grammar is given in `BNF_Grammar.txt`; the key
non-terminals are:

```
<program>             ::= <statement_list>
<statement_list>      ::= <statement> | <statement_list> <statement>
<statement>           ::= <labeled_instruction> | <instruction>
<labeled_instruction> ::= <label> ":" <instruction>

<instruction>         ::= <mov_instr> | <load_instr> | <store_instr>
                        | <addi_instr> | <add_instr> | <and_instr>
                        | <or_instr>  | <xor_instr> | <branch_instr>

<mem_addr>            ::= <register>
                        | <register> "+" <number>
                        | <register> "-" <number>

<immediate>           ::= <number> | "-" <number>
<register>            ::= "R0" .. "R7"
```

A few small design choices are worth highlighting:

* A label is **not** a free-standing statement -- it must be
  attached to an instruction (`<label> ":" <instruction>`). This
  matches the example in the handout and avoids the ambiguity of
  empty-label statements.
* `<immediate>` is split from `<number>` so that the parser, not
  the lexer, decides whether a leading `-` is a unary sign on an
  immediate (`addi R1,R2,-1`) or a subtraction inside a memory
  reference (`mem[R2-1]`).
* Each instruction has its own production. This costs a few extra
  rules but is exactly what gives us *Rule 6* and *Rule 8* for
  free: an unexpected token simply does not match any production
  and Bison reports it as a syntax error.

---

## 3. Lexical Analyzer (`yu_lexer.l`)

The lexer is a single Flex specification with these token classes:

| Category        | Patterns                                          |
|-----------------|---------------------------------------------------|
| Keywords        | `mov`, `load`, `store`, `addi`, `add`, `and`, `or`, `xor`, `blt`, `bgt`, `beq`, `mem` |
| Registers       | `R[0-9]+` -- numerically validated (R0..R7)       |
| Numbers         | `[0-9]+`  -- always unsigned at the lexer level   |
| Identifiers     | `[A-Za-z_][A-Za-z0-9_]*`                          |
| Punctuation     | `,` `:` `[` `]` `+` `-`                           |
| White-space     | Spaces, tabs, `\r`, newlines (tracked for errors) |
| Comments        | `// ...` and `# ...` to end of line               |

Two rules deserve a note:

* **Register range** -- the regex `R[0-9]+` matches everything,
  but the action checks the numeric value. `R8` and higher emit
  `Lexical error (line N): invalid register 'R8' (valid range is
  R0..R7)` and return an `ERR` token so the parser also flags it
  as a syntax error. This satisfies *Rule 5*.
* **Unsigned numbers** -- the lexer never returns a negative
  number. A leading minus is delivered as a separate `MINUS`
  token and consumed either by `<immediate>` (signed) or by
  `<mem_addr>` (offset). This avoids the classic conflict between
  `addi R1,R2,-1` and `mem[R2-1]`.

---

## 4. Syntax Analyzer (`yu_parser.y`)

The Bison file declares one `%union` with three "interesting"
field types -- `int`, `char *`, and `Instr *` -- and a small
`mem` aggregate so memory references can flow up the parse tree
as a single semantic value.

Each `<instruction>` rule is a thin wrapper:

```c
| ADDI REG COMMA REG COMMA immediate {
      Instr *i = new_instr(OP_ADDI, line_no);
      i->rd = $2; i->rs1 = $4; i->imm = $6;
      $$ = i;
  }
```

`<statement_list>` collects each finished `Instr *` and appends
it to the global `Program` (a singly-linked list with a `tail`
pointer for O(1) `append`).

**Error reporting** -- `yyerror()` prepends the current input
line number, so all messages look like

```
Syntax error (line 5): syntax error, unexpected ID, expecting REG
```

`%error-verbose` is enabled so Bison includes the unexpected and
expected token names, which is enough to localise every rule
violation in the handout (e.g. `mov FOO, 0` -> "expecting REG",
satisfying *Rule 6*; missing comma -> "expecting COMMA",
satisfying *Rule 7*).

---

## 5. AST

The AST is intentionally tiny -- one `Instr` struct per
instruction. Only the fields that an opcode actually uses are
filled, the rest stay zero-initialised:

```c
typedef struct Instr {
    OpCode op;
    char *label;     // optional, owned
    int rd, rs1, rs2;
    int imm;
    MemRef mem;      // for LOAD/STORE
    char *target;    // for BLT/BGT/BEQ
    int line;
    struct Instr *next;
} Instr;
```

A flat list (instead of a per-opcode tagged union) keeps the
unrolling pass extremely simple: it can index instructions like
an array, splice them, and clone them without dispatching on the
opcode for anything except memory adjustment.

The AST is pretty-printed back as YU Assembly via `print_program`,
which guarantees that a round-trip (`parse -> print`) reproduces
the program faithfully.

---

## 6. Loop Unrolling (`unroll.c`)

**Definition used.** Following the handout, a *loop* is a
contiguous sequence of instructions ending in **exactly one
backward branch** whose target label appears earlier in the
program.

**Algorithm.**

1.  Flatten the linked list into an array `arr[0..n-1]`.
2.  Scan once and record every backward branch as a
    `LoopInfo{start, end}` pair, where `start` is the index of
    the labelled head and `end` is the branch itself. Indices
    already covered by an enclosing loop are skipped so the same
    instructions are not unrolled twice.
3.  Rebuild the program list. Outside a loop, instructions are
    moved across verbatim. Inside a detected loop, the slice is
    transformed as follows:

    ```
    body_start ........ incr_start ........ body_end
       head + body          self-incrementing       backward
       (duplicable)         addi  Rx,Rx,k           branch
    ```

    * The *duplicable portion* is `arr[body_start .. incr_start-1]`.
      The trailing run of `addi Rx, Rx, k` instructions is treated
      as the *induction increments*; each `Rx` contributes a step
      value `step[Rx] += k`.
    * Emit the original duplicable portion (label included).
    * Emit a **cloned** copy of the duplicable portion with two
      adjustments:
        * the label is removed from the clone (only one head),
        * every `mem[Rx]`, `mem[Rx+M]`, `mem[Rx-M]` reference that
          uses an induction register is shifted by `step[Rx]`,
          collapsing back to `mem[Rx]` if the resulting offset is
          zero.
    * Emit the induction `addi`'s with their immediate doubled.
    * Emit the backward branch unchanged.

**Worked example.** On the textbook program (`tests/valid1.yu`)
this reproduces the handout's expected output exactly:

```
L: load  R1, mem[R2]
   store R1, mem[R3]
   load  R1, mem[R2+1]    <- duplicate, shifted by step(R2)=1
   store R1, mem[R3+1]    <- duplicate, shifted by step(R3)=1
   addi  R2, R2, 2        <- immediate doubled
   addi  R3, R3, 2
   blt   R2, R4, L
```

**General cases.**

* `valid2.yu` has two consecutive loops; the pass unrolls both
  independently and preserves the straight-line tail.
* `valid3.yu` has a *forward* branch (`beq ..., SKIP`) followed
  by a backward branch with step 2. Only the backward branch is
  treated as a loop, and the unrolled duplicate uses an offset of
  `+2` -- which is exactly `step(R4) = 2`.
* A program with no backward branch (e.g. the tail of
  `valid2.yu`) is left completely untouched.

**Cost.** The pass is `O(n^2)` worst case in the size of the
program (because for every branch we look back for the matching
label), but linear in practice because loops have small headers.
Memory allocation is one clone per duplicated instruction.

---

## 7. Bonus -- Symbol Table

`symtab.c` keeps two singly-linked lists:

* `labels` -- every `<label>` declared with its first definition
  line. Re-declaring a label is reported as a *Semantic error*.
* `refs` -- every `<label_ref>` consumed by a branch instruction.

After parsing finishes, `symtab_check_all()` cross-checks the two
lists and reports any branch target that does not resolve to a
declared label. The check is enabled by default and can be
disabled with `--no-symcheck`. Example:

```
$ cat /tmp/u.yu
    mov R0, 0
    mov R1, 5
    blt R0, R1, NOWHERE

$ ./yuasm /tmp/u.yu
Semantic error (line 3): branch target 'NOWHERE' does not refer to a declared label
Compilation failed with 1 error(s).
```

---

## 8. Mapping to the Language Rules

| Rule | Where enforced                                                                |
|-----:|--------------------------------------------------------------------------------|
| 1    | Every opcode has its own production in `yu_parser.y`.                          |
| 2    | The grammar allows any number of `labeled_instruction`s; branches refer to any `<label_ref>`. |
| 3    | `mem_addr` allows `REG`, `REG + NUM`, `REG - NUM`.                             |
| 4    | `and`/`or`/`xor` are three independent productions, and a program may consist of straight-line instructions only -- `valid2.yu`'s tail demonstrates this. |
| 5    | The lexer rejects `R8+` with a *Lexical error*.                                |
| 6    | The `MOV` production expects a `REG` -- `mov FOO,0` produces *Syntax error: expecting REG*. |
| 7    | Every operand list in every production starts with `COMMA` between operands; a missing comma is detected as an unexpected token. |
| 8    | Any deviation from the production right-hand sides fails to match and is reported. |

---

## 9. Sample Programs

* `tests/valid1.yu` -- handout's textbook example.
* `tests/valid2.yu` -- two consecutive loops, chained `and/or/xor`,
  `mem[REG+0]`, `mem[REG-1]`, and a negative immediate.
* `tests/valid3.yu` -- forward branch (not a loop), a backward
  branch with step 2, plus a straight-line tail.
* `tests/invalid1.yu` -- *Rule 5*: `mov R8, 0`.
* `tests/invalid2.yu` -- *Rule 6* and *Rule 7*: label in
  `mov`'s first operand, and a missing comma.
* `tests/invalid3.yu` -- *Rule 8*: malformed memory operand and
  missing `mem` keyword.

The expected behaviour for each is documented in the file
itself and exercised by `make test`.

---

## 10. How to Build and Run

```
make                       # builds ./yuasm
make test                  # runs every sample
./yuasm tests/valid1.yu
./yuasm tests/valid1.yu -o out.txt
./yuasm tests/valid1.yu --no-unroll
./yuasm tests/valid1.yu --no-symcheck
```

The implementation has no third-party dependencies beyond
`flex`, `bison` and a C99 compiler, and builds cleanly with
`-Wall` on macOS (`flex 2.6.4`, `bison 2.3`).

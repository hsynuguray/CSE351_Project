#ifndef YU_AST_H
#define YU_AST_H

#include <stdio.h>

typedef enum {
    OP_MOV,
    OP_LOAD,
    OP_STORE,
    OP_ADDI,
    OP_ADD,
    OP_AND,
    OP_OR,
    OP_XOR,
    OP_BLT,
    OP_BGT,
    OP_BEQ
} OpCode;

typedef enum {
    MEM_REG = 0,
    MEM_REG_PLUS,
    MEM_REG_MINUS
} MemMode;

typedef struct {
    MemMode mode;
    int reg;
    int offset;
} MemRef;

typedef struct Instr {
    OpCode op;
    char *label;
    int rd;
    int rs1;
    int rs2;
    int imm;
    MemRef mem;
    char *target;
    int line;
    struct Instr *next;
} Instr;

typedef struct Program {
    Instr *head;
    Instr *tail;
    int count;
} Program;

const char *op_name(OpCode op);

Instr *new_instr(OpCode op, int line);
Instr *clone_instr(const Instr *src);

void program_append(Program *p, Instr *i);
void program_clear_chain(Program *p);
void print_program(FILE *out, const Program *p);
void free_program(Program *p);

#endif

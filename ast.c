#include "ast.h"
#include <stdlib.h>
#include <string.h>

const char *op_name(OpCode op) {
    switch (op) {
        case OP_MOV:   return "mov";
        case OP_LOAD:  return "load";
        case OP_STORE: return "store";
        case OP_ADDI:  return "addi";
        case OP_ADD:   return "add";
        case OP_AND:   return "and";
        case OP_OR:    return "or";
        case OP_XOR:   return "xor";
        case OP_BLT:   return "blt";
        case OP_BGT:   return "bgt";
        case OP_BEQ:   return "beq";
    }
    return "???";
}

Instr *new_instr(OpCode op, int line) {
    Instr *i = (Instr *)calloc(1, sizeof(Instr));
    if (!i) { perror("calloc"); exit(1); }
    i->op = op;
    i->line = line;
    i->mem.mode = MEM_REG;
    return i;
}

Instr *clone_instr(const Instr *src) {
    Instr *d = (Instr *)calloc(1, sizeof(Instr));
    if (!d) { perror("calloc"); exit(1); }
    *d = *src;
    d->label  = src->label  ? strdup(src->label)  : NULL;
    d->target = src->target ? strdup(src->target) : NULL;
    d->next   = NULL;
    return d;
}

void program_append(Program *p, Instr *i) {
    i->next = NULL;
    if (!p->head) {
        p->head = p->tail = i;
    } else {
        p->tail->next = i;
        p->tail = i;
    }
    p->count++;
}

void program_clear_chain(Program *p) {
    p->head = p->tail = NULL;
    p->count = 0;
}

static void print_mem(FILE *out, const MemRef *m) {
    fprintf(out, "mem[R%d", m->reg);
    if (m->mode == MEM_REG_PLUS)  fprintf(out, "+%d", m->offset);
    if (m->mode == MEM_REG_MINUS) fprintf(out, "-%d", m->offset);
    fputc(']', out);
}

void print_program(FILE *out, const Program *p) {
    int line = 1;
    for (Instr *i = p->head; i; i = i->next, line++) {
        fprintf(out, "%3d  ", line);
        if (i->label) fprintf(out, "%s: ", i->label);
        else          fprintf(out, "   ");
        switch (i->op) {
            case OP_MOV:
                fprintf(out, "mov R%d, %d\n", i->rd, i->imm);
                break;
            case OP_LOAD:
                fprintf(out, "load R%d, ", i->rd);
                print_mem(out, &i->mem);
                fputc('\n', out);
                break;
            case OP_STORE:
                fprintf(out, "store R%d, ", i->rd);
                print_mem(out, &i->mem);
                fputc('\n', out);
                break;
            case OP_ADDI:
                fprintf(out, "addi R%d, R%d, %d\n", i->rd, i->rs1, i->imm);
                break;
            case OP_ADD:
            case OP_AND:
            case OP_OR:
            case OP_XOR:
                fprintf(out, "%s R%d, R%d, R%d\n",
                        op_name(i->op), i->rd, i->rs1, i->rs2);
                break;
            case OP_BLT:
            case OP_BGT:
            case OP_BEQ:
                fprintf(out, "%s R%d, R%d, %s\n",
                        op_name(i->op), i->rd, i->rs1,
                        i->target ? i->target : "?");
                break;
        }
    }
}

void free_program(Program *p) {
    Instr *i = p->head;
    while (i) {
        Instr *n = i->next;
        free(i->label);
        free(i->target);
        free(i);
        i = n;
    }
    p->head = p->tail = NULL;
    p->count = 0;
}

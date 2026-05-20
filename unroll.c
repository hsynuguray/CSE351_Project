/*  unroll.c -- loop unrolling (factor 2) over the YU Assembly AST.
 *
 *  Strategy
 *  --------
 *  1. Walk the linear instruction list and build an array view.
 *  2. Detect every backward branch:
 *         "a branch whose target label is declared earlier in
 *          the program."
 *  3. For each such branch the loop body is the slice
 *     [label_index .. branch_index].
 *  4. Inside that slice we recognise the trailing run of
 *     induction-style increments
 *          addi Rx, Rx, k
 *     just before the branch.  These give us the step value
 *     for every induction register.
 *  5. The unrolled body looks like:
 *
 *         <label>: <body without trailing addi's, without branch>
 *                  <copy of that body with mem offsets shifted by step>
 *                  <trailing addi's, immediate doubled>
 *                  <branch>
 *
 *  6. The original program list is rebuilt in place from the
 *     transformed slices.
 */

#include "unroll.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int start;   /* index of the labelled instruction */
    int end;     /* index of the backward branch     */
} LoopInfo;

static int is_branch(OpCode op) {
    return op == OP_BLT || op == OP_BGT || op == OP_BEQ;
}

static int is_self_incr(const Instr *i) {
    return i->op == OP_ADDI && i->rd == i->rs1;
}

static void shift_mem(Instr *ins, const int step[8], const int has[8]) {
    if (ins->op != OP_LOAD && ins->op != OP_STORE) return;
    int r = ins->mem.reg;
    if (!has[r]) return;

    int cur = 0;
    if (ins->mem.mode == MEM_REG_PLUS)  cur =  ins->mem.offset;
    if (ins->mem.mode == MEM_REG_MINUS) cur = -ins->mem.offset;

    cur += step[r];

    if (cur > 0) {
        ins->mem.mode   = MEM_REG_PLUS;
        ins->mem.offset = cur;
    } else if (cur < 0) {
        ins->mem.mode   = MEM_REG_MINUS;
        ins->mem.offset = -cur;
    } else {
        ins->mem.mode   = MEM_REG;
        ins->mem.offset = 0;
    }
}

int unroll_loops(Program *p) {
    int n = p->count;
    if (n == 0) return 0;

    Instr **arr = (Instr **)malloc(n * sizeof(Instr *));
    {
        int k = 0;
        for (Instr *i = p->head; i; i = i->next) arr[k++] = i;
    }

    LoopInfo *loops = (LoopInfo *)malloc(n * sizeof(LoopInfo));
    int n_loops = 0;
    int *consumed = (int *)calloc(n, sizeof(int));

    for (int i = 0; i < n; i++) {
        Instr *ins = arr[i];
        if (!is_branch(ins->op) || !ins->target) continue;
        for (int j = 0; j < i; j++) {
            if (arr[j]->label &&
                strcmp(arr[j]->label, ins->target) == 0) {
                /* Skip if this label has already been used as the
                 * start of another (more deeply nested) loop. */
                if (consumed[j]) break;
                loops[n_loops].start = j;
                loops[n_loops].end   = i;
                for (int k = j; k <= i; k++) consumed[k] = 1;
                n_loops++;
                break;
            }
        }
    }

    free(consumed);

    /* Detach all instructions so we can rebuild the program. */
    for (int k = 0; k < n; k++) arr[k]->next = NULL;
    program_clear_chain(p);

    int loop_idx = 0;
    int i = 0;
    while (i < n) {
        if (loop_idx < n_loops && i == loops[loop_idx].start) {
            int body_start = loops[loop_idx].start;
            int body_end   = loops[loop_idx].end;

            /* Find trailing self-incrementing addi's. */
            int incr_start = body_end;
            while (incr_start - 1 > body_start &&
                   is_self_incr(arr[incr_start - 1])) {
                incr_start--;
            }

            /* Collect step values. */
            int step[8] = {0};
            int has[8]  = {0};
            for (int k = incr_start; k < body_end; k++) {
                step[arr[k]->rd] += arr[k]->imm;
                has[arr[k]->rd]   = 1;
            }

            /* (1) Emit original duplicable portion (label + body
             *     without trailing incrs, without branch). */
            for (int k = body_start; k < incr_start; k++) {
                program_append(p, arr[k]);
            }

            /* (2) Emit the duplicate copy. */
            for (int k = body_start; k < incr_start; k++) {
                Instr *dup = clone_instr(arr[k]);
                free(dup->label); dup->label = NULL;   /* loop label only once */
                shift_mem(dup, step, has);
                program_append(p, dup);
            }

            /* (3) Emit trailing addi's with doubled immediate. */
            for (int k = incr_start; k < body_end; k++) {
                arr[k]->imm *= 2;
                program_append(p, arr[k]);
            }

            /* (4) Emit the backward branch unchanged. */
            program_append(p, arr[body_end]);

            i = body_end + 1;
            loop_idx++;
        } else {
            program_append(p, arr[i]);
            i++;
        }
    }

    free(arr);
    free(loops);
    return n_loops;
}

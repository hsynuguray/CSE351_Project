%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "unroll.h"
#include "symtab.h"

int yylex(void);
int yyerror(const char *msg);

int line_no = 1;
int error_count = 0;

extern FILE *yyin;

Program program;
%}

%union {
    int    ival;
    char  *sval;
    struct Instr  *instr;
    struct {
        MemMode mode;
        int reg;
        int offset;
    } mem;
}

%token MOV LOAD STORE ADDI ADD AND OR XOR BLT BGT BEQ MEM
%token COMMA COLON LBRACK RBRACK PLUS MINUS ERR
%token <ival> REG NUM
%token <sval> ID

%type <instr> stmt labeled_instruction instruction
%type <mem>   mem_addr
%type <ival>  immediate
%type <sval>  label_ref

%error-verbose

%%

program
    : stmt_list
    ;

stmt_list
    : stmt                  { if ($1) program_append(&program, $1); }
    | stmt_list stmt        { if ($2) program_append(&program, $2); }
    ;

stmt
    : labeled_instruction   { $$ = $1; }
    | instruction           { $$ = $1; }
    ;

labeled_instruction
    : ID COLON instruction  {
                                $3->label = $1;
                                symtab_add_label($1, line_no);
                                $$ = $3;
                            }
    ;

instruction
    : MOV REG COMMA immediate {
          Instr *i = new_instr(OP_MOV, line_no);
          i->rd = $2; i->imm = $4; $$ = i;
      }
    | LOAD REG COMMA MEM LBRACK mem_addr RBRACK {
          Instr *i = new_instr(OP_LOAD, line_no);
          i->rd = $2;
          i->mem.mode   = $6.mode;
          i->mem.reg    = $6.reg;
          i->mem.offset = $6.offset;
          $$ = i;
      }
    | STORE REG COMMA MEM LBRACK mem_addr RBRACK {
          Instr *i = new_instr(OP_STORE, line_no);
          i->rd = $2;
          i->mem.mode   = $6.mode;
          i->mem.reg    = $6.reg;
          i->mem.offset = $6.offset;
          $$ = i;
      }
    | ADDI REG COMMA REG COMMA immediate {
          Instr *i = new_instr(OP_ADDI, line_no);
          i->rd = $2; i->rs1 = $4; i->imm = $6;
          $$ = i;
      }
    | ADD REG COMMA REG COMMA REG {
          Instr *i = new_instr(OP_ADD, line_no);
          i->rd = $2; i->rs1 = $4; i->rs2 = $6;
          $$ = i;
      }
    | AND REG COMMA REG COMMA REG {
          Instr *i = new_instr(OP_AND, line_no);
          i->rd = $2; i->rs1 = $4; i->rs2 = $6;
          $$ = i;
      }
    | OR REG COMMA REG COMMA REG {
          Instr *i = new_instr(OP_OR, line_no);
          i->rd = $2; i->rs1 = $4; i->rs2 = $6;
          $$ = i;
      }
    | XOR REG COMMA REG COMMA REG {
          Instr *i = new_instr(OP_XOR, line_no);
          i->rd = $2; i->rs1 = $4; i->rs2 = $6;
          $$ = i;
      }
    | BLT REG COMMA REG COMMA label_ref {
          Instr *i = new_instr(OP_BLT, line_no);
          i->rd = $2; i->rs1 = $4; i->target = $6;
          symtab_use_label($6, line_no);
          $$ = i;
      }
    | BGT REG COMMA REG COMMA label_ref {
          Instr *i = new_instr(OP_BGT, line_no);
          i->rd = $2; i->rs1 = $4; i->target = $6;
          symtab_use_label($6, line_no);
          $$ = i;
      }
    | BEQ REG COMMA REG COMMA label_ref {
          Instr *i = new_instr(OP_BEQ, line_no);
          i->rd = $2; i->rs1 = $4; i->target = $6;
          symtab_use_label($6, line_no);
          $$ = i;
      }
    ;

mem_addr
    : REG                   { $$.mode = MEM_REG;       $$.reg = $1; $$.offset = 0;  }
    | REG PLUS  NUM         { $$.mode = MEM_REG_PLUS;  $$.reg = $1; $$.offset = $3; }
    | REG MINUS NUM         { $$.mode = MEM_REG_MINUS; $$.reg = $1; $$.offset = $3; }
    ;

immediate
    : NUM                   { $$ =  $1; }
    | MINUS NUM             { $$ = -$2; }
    ;

label_ref
    : ID                    { $$ = $1; }
    ;

%%

int yyerror(const char *msg) {
    fprintf(stderr, "Syntax error (line %d): %s\n", line_no, msg);
    error_count++;
    return 0;
}

static void usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [options] <input.yu>\n"
        "  --no-unroll        do not perform loop unrolling\n"
        "  --no-symcheck      skip semantic label-resolution check\n"
        "  -o <file>          write final program to <file> (default: stdout)\n"
        "  -h, --help         show this help\n",
        prog);
}

int main(int argc, char **argv) {
    const char *in_path  = NULL;
    const char *out_path = NULL;
    int do_unroll  = 1;
    int do_symcheck = 1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]); return 0;
        } else if (strcmp(argv[i], "--no-unroll") == 0) {
            do_unroll = 0;
        } else if (strcmp(argv[i], "--no-symcheck") == 0) {
            do_symcheck = 0;
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage(argv[0]);
            return 2;
        } else {
            in_path = argv[i];
        }
    }

    if (in_path) {
        yyin = fopen(in_path, "r");
        if (!yyin) { perror(in_path); return 1; }
    }

    program.head = program.tail = NULL; program.count = 0;

    int parse_rc = yyparse();

    if (do_symcheck) symtab_check_all();

    if (parse_rc != 0 || error_count > 0) {
        fprintf(stderr, "\nCompilation failed with %d error(s).\n", error_count);
        if (yyin && yyin != stdin) fclose(yyin);
        free_program(&program);
        symtab_free();
        return 1;
    }

    FILE *out = stdout;
    if (out_path) {
        out = fopen(out_path, "w");
        if (!out) { perror(out_path); return 1; }
    }

    fprintf(out, "; ------------------------------------------------------------\n");
    fprintf(out, "; Original program (%d instruction%s)\n",
            program.count, program.count == 1 ? "" : "s");
    fprintf(out, "; ------------------------------------------------------------\n");
    print_program(out, &program);

    if (do_unroll) {
        int n_loops = unroll_loops(&program);
        fprintf(out, "\n; ------------------------------------------------------------\n");
        fprintf(out, "; After loop unrolling (factor 2)  --  %d loop%s unrolled\n",
                n_loops, n_loops == 1 ? "" : "s");
        fprintf(out, "; ------------------------------------------------------------\n");
        print_program(out, &program);
    }

    if (out != stdout) fclose(out);
    if (yyin && yyin != stdin) fclose(yyin);
    free_program(&program);
    symtab_free();
    return 0;
}

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "yu_parser.tab.h"

extern int line_no;
extern int error_count;

static void lex_error(const char *fmt, const char *what) {
    fprintf(stderr, "Lexical error (line %d): ", line_no);
    fprintf(stderr, fmt, what);
    fputc('\n', stderr);
    error_count++;
}
%}

%option noyywrap nounput noinput

DIGIT       [0-9]
LETTER      [A-Za-z]

%%

[ \t\r]+                    { /* skip whitespace */ }
\n                          { line_no++; }
"//"[^\n]*                  { /* line comment */ }
"#"[^\n]*                   { /* line comment */ }

"mov"                       { return MOV; }
"load"                      { return LOAD; }
"store"                     { return STORE; }
"addi"                      { return ADDI; }
"add"                       { return ADD; }
"and"                       { return AND; }
"or"                        { return OR;  }
"xor"                       { return XOR; }
"blt"                       { return BLT; }
"bgt"                       { return BGT; }
"beq"                       { return BEQ; }
"mem"                       { return MEM; }

"R"{DIGIT}+ {
    int n = atoi(yytext + 1);
    if (n < 0 || n > 7) {
        lex_error("invalid register '%s' (valid range is R0..R7)", yytext);
        return ERR;
    }
    yylval.ival = n;
    return REG;
}

{DIGIT}+                    { yylval.ival = atoi(yytext); return NUM; }

({LETTER}|_)({LETTER}|{DIGIT}|_)* {
    yylval.sval = strdup(yytext);
    return ID;
}

","                         { return COMMA;  }
":"                         { return COLON;  }
"["                         { return LBRACK; }
"]"                         { return RBRACK; }
"+"                         { return PLUS;   }
"-"                         { return MINUS;  }

. {
    lex_error("unexpected character '%s'", yytext);
    return ERR;
}

%%

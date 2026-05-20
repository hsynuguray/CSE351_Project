/*  symtab.c -- semantic check (BONUS).
 *  Builds a list of declared labels and a list of label references,
 *  then verifies that every branch target resolves to a declared
 *  label.  A duplicate label declaration is also reported.
 */

#include "symtab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int error_count;

typedef struct LabelEntry {
    char *name;
    int   line;
    struct LabelEntry *next;
} LabelEntry;

static LabelEntry *labels = NULL;
static LabelEntry *refs   = NULL;

static LabelEntry *find(LabelEntry *list, const char *name) {
    for (LabelEntry *e = list; e; e = e->next)
        if (strcmp(e->name, name) == 0) return e;
    return NULL;
}

static LabelEntry *prepend(LabelEntry **list, const char *name, int line) {
    LabelEntry *e = (LabelEntry *)malloc(sizeof(LabelEntry));
    e->name = strdup(name);
    e->line = line;
    e->next = *list;
    *list = e;
    return e;
}

void symtab_add_label(const char *name, int line) {
    LabelEntry *prev = find(labels, name);
    if (prev) {
        fprintf(stderr,
                "Semantic error (line %d): label '%s' already declared at line %d\n",
                line, name, prev->line);
        error_count++;
        return;
    }
    prepend(&labels, name, line);
}

void symtab_use_label(const char *name, int line) {
    prepend(&refs, name, line);
}

void symtab_check_all(void) {
    for (LabelEntry *r = refs; r; r = r->next) {
        if (!find(labels, r->name)) {
            fprintf(stderr,
                    "Semantic error (line %d): branch target '%s' "
                    "does not refer to a declared label\n",
                    r->line, r->name);
            error_count++;
        }
    }
}

static void free_list(LabelEntry *list) {
    while (list) {
        LabelEntry *n = list->next;
        free(list->name);
        free(list);
        list = n;
    }
}

void symtab_free(void) {
    free_list(labels); labels = NULL;
    free_list(refs);   refs   = NULL;
}

#ifndef YU_SYMTAB_H
#define YU_SYMTAB_H

void symtab_add_label(const char *name, int line);
void symtab_use_label(const char *name, int line);
void symtab_check_all(void);
void symtab_free(void);

#endif

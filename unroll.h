#ifndef YU_UNROLL_H
#define YU_UNROLL_H

#include "ast.h"

/* Detect every backward branch in the program and unroll the
 * surrounding loop by a factor of 2.  Returns the number of
 * loops that were unrolled.
 */
int unroll_loops(Program *p);

#endif

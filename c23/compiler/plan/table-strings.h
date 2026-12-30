#ifndef COMPILER_PLAN_TABLE_STRINGS_H
#define COMPILER_PLAN_TABLE_STRINGS_H
#include "plan.h"

#if EXACT_CANVAS_DRAW
void plan_each_table_string(const struct plan *plan, void (*visit)(void *, struct str_id), void *context);
#endif
#endif

#ifndef COMPILER_CORE_LINK_THEME_BATCH_H
#define COMPILER_CORE_LINK_THEME_BATCH_H
#include "core-link.h"

// Parse a set of declarations under one tuple, sharing the enclosing batch's tables.
bool theme_batch_at_bool(const struct plan *plan, size_t tuple, bool (*parse)(void *context), void *context);

#endif

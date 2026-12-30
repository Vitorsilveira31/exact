#ifndef COMPILER_WEB_INERT_H
#define COMPILER_WEB_INERT_H
#include "projection.h"

void web_inert_prepare(struct web_projection *context);
bool web_inert_modal(const struct web_projection *context);
struct slice web_inert_covered(const struct web_projection *context);
struct slice web_inert_blocks(const struct web_projection *context, struct slice node);
#endif

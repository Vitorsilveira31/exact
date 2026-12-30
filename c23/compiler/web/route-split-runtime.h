#ifndef COMPILER_WEB_ROUTE_SPLIT_RUNTIME_H
#define COMPILER_WEB_ROUTE_SPLIT_RUNTIME_H
#include "projection.h"

void web_split_style(struct web_projection *context);
bool web_split_runtime(struct web_projection *context, struct builder *out, struct slice *error);
void web_split_commit(struct web_projection *context, struct builder *out);
#endif

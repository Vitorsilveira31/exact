#ifndef COMPILER_WEB_SHAPES_H
#define COMPILER_WEB_SHAPES_H
#include "projection.h"

void web_shapes_prepare(struct web_projection *context);
bool web_shape_listener(struct web_projection *context, const struct handlers_row *handler, uint32_t site,
                        uint32_t node, struct slice action, struct slice *error);
#endif

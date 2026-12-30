#ifndef COMPILER_WEB_STREAMS_H
#define COMPILER_WEB_STREAMS_H
#include "projection.h"

bool web_has_streams(const struct web_projection *context);
bool web_stream_targets(struct web_projection *context, struct u32_set *targets,
                        struct slice *rows, struct slice *error);
bool web_stream_runtime(struct web_projection *context, struct slice rows,
                        bool (*action)(struct web_projection *, uint32_t, uint32_t,
                                       struct slice *, struct slice *),
                        struct builder *out, struct slice *error);
#endif

#ifndef COMPILER_WEB_DEVELOPMENT_H
#define COMPILER_WEB_DEVELOPMENT_H
#include "projection.h"
#include "publish.h"

static inline bool web_development(const struct web_projection *context) {
    return context->recording && context->recording->development;
}

static inline bool web_test_hooks(const struct web_projection *context) {
    return web_development(context) && context->recording->test_hooks;
}

bool web_development_session(struct web_projection *context, struct builder *runtime,
                             struct builder *settle, struct slice *error);
bool web_development_view(struct web_projection *context, const struct regions_row *row, uint32_t arm, uint32_t id,
                          bool visible, bool (*emit)(void *, uint32_t, struct slice *), void *data, struct slice *error);
#endif

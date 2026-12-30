#ifndef COMPILER_WEB_HOST_SOURCES_H
#define COMPILER_WEB_HOST_SOURCES_H
#include "projection.h"

struct web_watches {
    struct slice_set fields;
    bool any, viewport;
};

bool web_host_source(struct slice source);
bool web_clock_language(const struct plan *plan);
bool web_host_answer(const struct plan *plan, const struct resources_row *row, struct plan_value *initial,
                     struct builder *sample, struct web_watches *watches, struct slice *error);
void web_host_observe(const struct web_watches *watches, struct builder *script);
#endif

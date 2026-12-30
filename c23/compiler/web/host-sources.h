#ifndef COMPILER_WEB_HOST_SOURCES_H
#define COMPILER_WEB_HOST_SOURCES_H
#include "projection.h"

struct web_watches {
    struct slice_set fields, viewport_fields;
    bool any, viewport, order_scroll, selected;
};

bool web_host_source(struct slice source);
bool web_viewport_source(const struct plan *plan);
void web_host_select(const struct plan *plan, struct web_watches *watches);
bool web_clock_language(const struct plan *plan);
bool web_language_read(const struct web_projection *context, struct u32_set slots);
bool web_host_answer(const struct plan *plan, const struct resources_row *row, struct plan_value *initial,
                     struct builder *sample, struct web_watches *watches, struct slice *error);
void web_host_observe(const struct web_watches *watches, struct builder *script);
#endif

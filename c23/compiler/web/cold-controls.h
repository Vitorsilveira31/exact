#ifndef COMPILER_WEB_COLD_CONTROLS_H
#define COMPILER_WEB_COLD_CONTROLS_H
#include "projection.h"

struct web_early_controls {
    struct u32_set buttons, choices, submitters, held, kept, picks;
    struct u32_slice_map waiting;
    bool admitted, text, calendar, checked, range, select, active, routed;
    bool queued, large, still, point, fragment;
    struct slice blocked, target_blocked;
    size_t before_drain;
};

void web_cold_mount(struct web_projection *context, uint32_t site, struct slice tag, bool enabled);
void web_cold_handler(const struct web_projection *context, uint32_t site, enum event_kind kind, uint32_t node,
                      struct builder *out);
void web_cold_prepare(struct web_projection *context);
void web_cold_recorder(const struct web_page *page, bool starts, struct builder *out);
void web_cold_drain(const struct web_page *page, bool single, struct builder *out);
void web_cold_candidates(const struct web_projection *context, struct web_early_controls *cold);
void web_cold_measure(const struct web_page *page, struct slice start, struct slice offline);
void web_cold_report(const struct web_projection *context, const struct source_map *map,
                     struct slice file, struct web_build *build);
void web_cold_notes(struct builder *out, const struct json *needs);
#endif

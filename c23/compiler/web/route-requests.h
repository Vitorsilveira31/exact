#ifndef COMPILER_WEB_ROUTE_REQUESTS_H
#define COMPILER_WEB_ROUTE_REQUESTS_H
#include "projection.h"

// web/src/active/reach.rs. Keep route aliases and moves separate from a direct top(nav).
struct route_reads {
    bool slots, moves, back, stack, depth, tabs, tab, record, alias_top, opens, locale, location;
};

bool web_arm_shown(const struct plan *plan, struct u32_option arm);
bool web_has_visit(const struct plan *plan);
struct route_reads web_route_reached(const struct plan *plan);

struct web_requests {
    struct launch_row_slice_list rows;
    struct slice_slice_launch_set_launch_option_triple_list refused;
    struct slice digest;
    uint32_t first_page;
    bool large, answers;
};
struct web_request_head {
    struct slice script, preconnect, digest;
    struct u32_set formatters;
    bool startup, dormant, constant;
};

static inline bool web_launched(const struct web_projection *context) {
    return context->early && context->early->script.length;
}

static inline bool web_sent_answers(const struct web_projection *context) {
    return context->early && context->early->digest.length;
}

static inline bool web_startup(const struct web_projection *context) {
    return context->early && context->early->startup;
}

bool web_route_session(const struct web_projection *context);
bool web_stream_routes(const struct web_projection *context, const struct source_map *map,
                       struct json_list *findings, struct slice *error);
struct web_requests web_requests_prepare(const struct web_projection *context, bool session);
bool web_request_document(struct web_projection *context, struct web_requests *requests,
                          struct slice *error);
void web_attach_launch(const struct web_projection *context, struct builder *out);
void web_launch_take(const struct web_projection *context, struct builder *out);
void web_request_answers(const struct web_projection *page, bool keyed, struct builder *out);
void web_startup_begin(const struct web_projection *page, struct builder *out);
void web_startup_end(const struct web_projection *page, struct builder *out);
#endif

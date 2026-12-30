#ifndef COMPILER_WEB_ROUTE_LOADING_H
#define COMPILER_WEB_ROUTE_LOADING_H
#include "projection.h"

struct web_route_page {
    struct slice file, url;
    uint32_t route;
    struct u32_list visible;
    struct u32_set emitted, sites, arms, uses;
    struct slice_set targets;
    struct json reason;
    bool activation, fixed;
};

struct web_route_reports;
bool web_route_panel(const struct plan *plan, const struct regions_row *row);
bool web_route_fixed(const struct web_projection *context, const struct regions_row *region);
bool web_route_addressed(const struct plan *plan);
bool web_route_moves_without_link(const struct plan *plan);
bool web_history_stacks(const struct plan *plan);
void web_route_report_begin(struct web_projection *context, struct slice url, struct slice file);
void web_route_report_node(struct web_projection *context, uint32_t site);
void web_route_report_end(struct web_projection *context, struct slice app_head);
bool web_route_reports_finish(struct web_projection *context, bool wrote_notfound, struct web_build *build,
                              struct slice *error);
void web_route_report_text(struct builder *out, const struct json *loading);
struct json web_static_reason(struct web_projection *context, const struct web_route_page *page);
#endif

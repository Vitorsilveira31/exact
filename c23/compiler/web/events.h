// DOM delivery helpers used by the page script and each mounted listener.
#ifndef COMPILER_WEB_EVENTS_H
#define COMPILER_WEB_EVENTS_H
#include "actions.h"

bool web_event_helpers(struct web_projection *context, bool *source_branches, struct builder *script,
                       struct slice *error);
bool web_dom_retire(const struct plan *plan);
bool web_selects_source(const struct plan *plan, const struct nodes_row *node);
struct slice web_hold_point(bool offsets);
bool web_dom_listener(const struct nodes_row *site, enum event_kind event, uint32_t node, struct builder *out);
bool web_carried_at(const struct plan *plan, uint32_t site, const struct handlers_row *handler,
                    struct builder *out, struct slice *error);
#endif

// Browser activation for a settled page.
#ifndef COMPILER_WEB_ACTIONS_H
#define COMPILER_WEB_ACTIONS_H
#include "../plan/plan.h"

struct web_projection;
struct web_actions;
struct web_scope;
struct web_timers;

bool web_route_blur(const struct web_projection *context);
void web_turn(struct web_projection *context, const struct web_timers *timers, bool reads,
              bool persist, struct builder *out);
bool web_keyboard_event(enum event_kind event);
bool web_clipboard_runtime(const struct web_projection *context, struct builder *script, struct slice *error);
void web_clipboard_listener(const struct plan *plan, uint32_t site, uint32_t node,
                            const struct handlers_row *handler, struct builder *out);
bool web_carried(const struct plan *plan, const struct handlers_row *handler, struct builder *out,
                 struct slice *error);
struct slice web_plain_attribute(uint16_t id, struct slice tag);
bool web_mount(struct web_projection *context, struct web_scope *scope, struct slice *error);
bool web_actions_begin(struct web_projection *context, struct slice *error);
void web_press_keys(struct web_projection *context);
bool web_region_changes(struct web_projection *context, uint32_t region);
bool web_live_rows(struct web_projection *context, struct web_scope *scope, uint32_t initial_count,
                   bool (*emit)(void *data, uint32_t arm, struct slice *error), void *data,
                   bool (*initial)(void *data, struct slice *error), struct slice *error);
bool web_live_when(struct web_projection *context, struct web_scope *scope, bool initial,
                   bool (*emit)(void *data, uint32_t arm, struct slice *error), void *data,
                   struct slice *error);
bool web_head_hidden(const struct web_projection *context);
bool web_defer_binding(struct web_projection *context, struct plan_code code);
bool web_changing_branch(const struct web_projection *context);
bool web_live_node(struct web_projection *context, uint32_t site, struct slice tag, struct slice *error);
bool web_actions_finish(struct web_projection *context, struct slice *error);

#endif

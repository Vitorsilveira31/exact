#ifndef COMPILER_WEB_ACTION_BODY_H
#define COMPILER_WEB_ACTION_BODY_H
#include "timers.h"
#include "resources.h"
#include "webmcp.h"

struct web_actions {
    struct web_timers timers;
    struct web_resources resources;
    struct builder mutation_helpers;
    struct u32_set writable, slots, checks, hydration;
    struct u64_set emitted;
    struct u32_list result_actions;
    struct builder nodes, bodies, listeners, values, updates;
    uint32_t node_count, value_count, branch_count, rows, callback_depth;
    bool router_writes, opens_window, route_dynamic, languages, child_handlers, template, swaps;
    struct slice root, guard;
    bool press_keys, hover, hover_box, baked_rows, text_patch;
    uint32_t gestures;
    struct web_tool_list tools;
    struct slice tool_rows;
    bool tool;
};

static inline bool web_action_unsupported(struct slice *error, struct slice what) {
    *error = format("Use the full web publisher for {}", what);
    return false;
}

bool web_action_depends(struct web_projection *context, struct plan_code code, bool capture);
bool web_action_body(struct web_projection *context, uint32_t id, struct slice *error);
bool web_action_update(struct web_projection *context, uint32_t id, struct slice *error);
#endif

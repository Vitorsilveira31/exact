// engine/core-plan/src/display_scope.rs
#include "core-plan.h"

// A walk position of `display_scope_guard_frames_false`: an arm reached at a depth after some steps.
struct walk_path {
    struct u32_option arm;
    size_t depth, steps;
};

static int walk_path_order(const void *a, const void *b) {
    const struct walk_path *x = a, *y = b;
    if (x->arm.some != y->arm.some)
        return x->arm.some ? 1 : -1;
    int c = x->arm.some ? u32_order(&x->arm.value, &y->arm.value) : 0;
    if (c == 0)
        c = size_order(&x->depth, &y->depth);
    if (c == 0)
        c = size_order(&x->steps, &y->steps);
    return c;
}

LIST(walk_path_list, struct walk_path);
SET(walk_path_set, struct walk_path, walk_path_order);

// A fill enters its caller without adding a frame, as in core-regions' CallerScope.
// Sibling calls share no nesting budget. Coalesce paths with the same frame
// depth and remaining budget, and bound cycles along each path.
// display_scope.rs:60-117
bool display_scope_guard_frames_false(bool shared, const struct plan *p, const struct fill_callers *fills,
                                      struct u32_option arm, bool (*target)(void *context, uint32_t, size_t),
                                      void *target_context, bool (*accepts)(void *context, uint32_t, bool),
                                      void *accepts_context) {
    struct walk_path_list pending = {};
    struct walk_path_set queued = {};
    size_t depth = 0, steps = 0;
    bool across_fill = false;
    while (steps <= MAX_SITE_DEPTH) {
        if (!arm.some)
            return false;
        uint32_t id = arm.value;
        steps++;
        const struct regions_row *region = plan_region(p, plan_arm(p, id)->region);
        // Without components, a fill is found only through the callers the scope was given.
        struct bool_u32_option_u32_option_list_triple_option callers =
            fills ? fill_callers_caller(fills, id) : (struct bool_u32_option_u32_option_list_triple_option){};
        if (callers.some) {
            struct bool_u32_option_u32_option_list_triple hit = callers.value;
            if (hit.first || (!shared && hit.third.count))
                return false;
            for (uint32_t k = 0; k < hit.third.count; k++) {
                struct u32_option other = hit.third.at[k];
                struct walk_path path = {other, depth, steps};
                if (!u32_option_equal(other, hit.second) && walk_path_set_add(&queued, path))
                    PUSH(&pending, path);
            }
            arm = hit.second;
            across_fill = true;
            continue;
        }
        if (!target(target_context, id, depth)) {
            arm = region->arm;
            depth++;
            continue;
        }
        if (!accepts(accepts_context, id, across_fill))
            return false;
        struct walk_path *next = POP(&pending);
        if (!next)
            return true;
        arm = next->arm;
        depth = next->depth;
        steps = next->steps;
    }
    return false;
}

// The state that `display_scope_guard_payload_false` collects along its walk.
struct payload_walk {
    const struct plan *p;
    enum opcode op;
    const struct regions_row *source;
};

static bool payload_walk_target(void *context, uint32_t id, size_t level) {
    (void)id;
    return level == *(const size_t *)context;
}

static bool payload_walk_inspect(void *context, uint32_t id, bool across_fill) {
    struct payload_walk *scan = context;
    (void)across_fill;
    const struct regions_row *row = plan_region(scan->p, plan_arm(scan->p, id)->region);
    scan->source = row;
    if (scan->op == OPCODE_LOAD_BOUND)
        return row->kind == REGION_KIND_MATCH && row->arms.start == id;
    return row->kind == REGION_KIND_EACH;
}

// A scalar comparison needs one unambiguous subject. A display guard can use
// a shared fill when every path carries the requested kind of payload.
// display_scope.rs:194-226
const struct regions_row *display_scope_guard_payload_false(bool shared, const struct plan *p,
                                                            const struct callers *callers,
                                                            struct u32_option arm, size_t depth,
                                                            enum opcode op) {
    struct payload_walk scan = {p, op, nullptr};
    if (!display_scope_guard_frames_false(shared, p, callers ? &callers->fills : nullptr, arm,
                                          payload_walk_target, &depth, payload_walk_inspect, &scan))
        return nullptr;
    return scan.source;
}

// display_scope.rs:413-418
const struct callers *display_scope_callers_false(const struct display_scope *self) {
    (void)self;
    return nullptr;
}

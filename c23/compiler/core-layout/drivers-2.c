// engine/core-layout/src/drivers.rs
#include "core-layout.h"

static struct layout_driver *drivers_driver_flex_buttons_without_inline(void);

// drivers.rs:24-42
struct solver_registry core_layout_drivers_registry(bool tier2, bool grid,
                                                    bool (*flex)(struct node_key,
                                                                 const struct question_kind *,
                                                                 struct solver_frame **out,
                                                                 struct layout_refusal *error)) {
    struct solver_registry reg = solver_registry_new(tier2 ? layout_block_block_factory
                                                           : layout_block_block_factory_with_measured_leaves);
    if (flex)
        reg.flex = flex;
    if (grid) {
        if (tier2)
            table_register_inline_grid_and_table(&reg);
        else
            table_register_grid_and_table(&reg);
    }
    solver_registry_register_measured_leaves(&reg);
    return reg;
}

// The solver factories of a driver and the buttons it lays out.
struct measured_context {
    struct node_key_bool_solver_pair_map *buttons;
    bool (*block)(struct node_key, const struct question_kind *, struct solver_frame **out,
                  struct layout_refusal *error);
    bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    bool (*grid)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    // Created by the first flex button; a frame whose `self` is null is an empty cell.
    struct solver_frame *spare;
};

// A button's own solver: the factory of its inner solver, and the spare cell when that is a flex.
struct measured_button {
    struct node_key node;
    bool (*factory)(struct node_key, const struct question_kind *, struct solver_frame **out,
                    struct layout_refusal *error);
    struct solver_frame *spare;
};

// drivers.rs:78
static bool measured_buttons_active(void *context) {
    return ((struct node_key_bool_solver_pair_map *)context)->count != 0;
}

// drivers.rs:54-61
// A button can outlive nested buttons. Only the inner solver, once finished, may lend its scratch
// to the next question in this driver.
static bool measured_button_make(void *context, const struct question_kind *kind, struct solver_frame **out,
                                 struct layout_refusal *error) {
    struct measured_button *m = context;
    if (!m->spare)
        return m->factory(m->node, kind, out, error);
    struct solver_frame *frame = m->spare->self ? BOX(*m->spare) : nullptr;
    *m->spare = (struct solver_frame){};
    if (!(frame && frame->recycle(frame->self, m->node, kind))) {
        if (!m->factory(m->node, kind, &frame, error))
            return false;
    }
    *out = BOX(button_flex_as_solver_frame(BOX((struct button_flex){frame, m->spare})));
    return true;
}

// drivers.rs:80-106
static struct solver_frame_mut_layout_refusal_result_option measured_button_query(
    void *context, const struct job_question *q) {
    struct measured_context *c = context;
    struct bool_solver_pair *entry = node_key_bool_solver_pair_map_get(*c->buttons, q->node);
    if (!entry)
        return (struct solver_frame_mut_layout_refusal_result_option){};
    bool fits = entry->first;
    enum solver inner = entry->second;
    bool (*factory)(struct node_key, const struct question_kind *, struct solver_frame **out,
                    struct layout_refusal *error);
    switch (inner) {
    case SOLVER_FLEX:
        factory = c->flex;
        if (!c->spare)
            c->spare = NEW(struct solver_frame);
        break;
    case SOLVER_GRID:
        factory = c->grid;
        break;
    default:
        factory = c->block;
        break;
    }
    struct measured_button *make = BOX(((struct measured_button){
        .node = q->node,
        .factory = factory,
        .spare = inner == SOLVER_FLEX ? c->spare : nullptr,
    }));
    struct button_frame frame = button_frame_new(&q->kind, fits, measured_button_make, make);
    struct solver_frame_mut_layout_refusal_result ok = {
        .ok = true,
        .value = BOX(button_frame_as_solver_frame(BOX(frame))),
    };
    return (struct solver_frame_mut_layout_refusal_result_option){true, ok};
}

// drivers.rs:64-109, with GRID = false and BUTTONS = true
struct core_layout_driver drivers_measured_false_true(bool (*flex)(
    struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error)) {
    struct solver_registry reg = core_layout_drivers_registry(false, false, flex);
    struct node_key_bool_solver_pair_map *buttons = NEW(struct node_key_bool_solver_pair_map);
    struct measured_context *context = BOX(((struct measured_context){
        .buttons = buttons,
        .block = reg.block,
        .flex = reg.flex,
        .grid = reg.grid,
    }));
    reg = solver_registry_with_guarded_configured_factory(reg, measured_buttons_active, buttons,
                                                          measured_button_query, context);
    return core_layout_driver_new(reg, buttons);
}

// drivers.rs:144-157
struct layout_driver *drivers_driver_all_tier2(void) {
    struct solver_registry reg = core_layout_drivers_registry(true, true, layout_flex_flex_factory);
    return inline_finish_tier2(reg);
}

// drivers.rs:144-157
static struct layout_driver *drivers_driver_flex_buttons_without_inline(void) {
    struct core_layout_driver driver = drivers_measured_false_true(layout_flex_measured_flex_factory);
    return BOX(core_layout_driver_as_layout_driver(BOX(driver)));
}

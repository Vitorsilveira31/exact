// engine/core-layout/src/drivers.rs
#include "core-layout.h"

// drivers.rs:12-21
struct solver_factory drivers_flex_mode_factory(enum drivers_flex_mode self, bool tier2) {
    switch (self) {
    case DRIVERS_FLEX_MODE_OFF:
        return (struct solver_factory){};
    case DRIVERS_FLEX_MODE_ROWS:
        return (struct solver_factory){tier2 ? layout_flex_row_factory : layout_flex_measured_row_factory};
    case DRIVERS_FLEX_MODE_FULL:
        return (struct solver_factory){tier2 ? layout_flex_flex_factory : layout_flex_measured_flex_factory};
    }
    UNREACHABLE("unknown flex mode");
}

// drivers.rs:24-42
struct solver_registry drivers_registry(bool (*flex)(struct node_key, const struct question_kind *,
                                                     struct solver_frame **out,
                                                     struct layout_refusal *error)) {
    struct solver_registry reg = solver_registry_new(layout_block_block_factory_with_measured_leaves);
    if (flex)
        reg.flex = flex;
    table_register_grid_and_table(&reg);
    solver_registry_register_measured_leaves(&reg);
    return reg;
}

// drivers.rs:54-61
// The spare cell is the solver frame by value, so a frame whose `self` is null is an empty cell.
struct frame_step button_flex_step(struct button_flex *self, struct step_context *ctx,
                                   struct job_budget *budget) {
    struct solver_frame *frame = self->frame;
    struct frame_step step = frame->step(frame->self, ctx, budget);
    if (step.kind == FRAME_STEP_FINISH && frame->prepare_for_pool(frame->self)) {
        *self->spare = *frame;
        self->frame = nullptr;
    }
    return step;
}

// The shared spare cell of a button, its button's inner solver and the frame it makes.
struct button_make {
    struct node_key node;
    bool (*factory)(struct node_key, const struct question_kind *, struct solver_frame **out,
                    struct layout_refusal *error);
    // Null unless the inner solver is a flex, which may lend and borrow the spare.
    struct solver_frame *spare;
};

// drivers.rs:88-104
static bool drivers_button_make(void *context, const struct question_kind *kind, struct solver_frame **out,
                                struct layout_refusal *error) {
    struct button_make *m = context;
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

struct button_query {
    struct node_key_bool_solver_pair_map *buttons;
    bool (*block)(struct node_key, const struct question_kind *, struct solver_frame **out,
                  struct layout_refusal *error);
    bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    bool (*grid)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    struct solver_frame *spare;
};

// drivers.rs:78
static bool drivers_buttons_active(void *context) {
    return ((struct node_key_bool_solver_pair_map *)context)->count != 0;
}

// drivers.rs:80-106
static struct solver_frame_mut_layout_refusal_result_option drivers_button_query(
    void *context, const struct job_question *q) {
    struct button_query *c = context;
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
        break;
    case SOLVER_GRID:
        factory = c->grid;
        break;
    default:
        factory = c->block;
        break;
    }
    struct button_make *make = BOX(((struct button_make){
        .node = q->node,
        .factory = factory,
        .spare = inner == SOLVER_FLEX ? c->spare : nullptr,
    }));
    struct button_frame frame = button_frame_new(&q->kind, fits, drivers_button_make, make);
    struct solver_frame_mut_layout_refusal_result ok = {
        .ok = true,
        .value = BOX(button_frame_as_solver_frame(BOX(frame))),
    };
    return (struct solver_frame_mut_layout_refusal_result_option){true, ok};
}

// drivers.rs:64-109, with BUTTONS = true
struct core_layout_driver drivers_measured(bool (*flex)(struct node_key, const struct question_kind *,
                                                        struct solver_frame **out,
                                                        struct layout_refusal *error)) {
    struct solver_registry reg = drivers_registry(flex);
    struct node_key_bool_solver_pair_map *buttons = NEW(struct node_key_bool_solver_pair_map);
    struct button_query *query = BOX(((struct button_query){
        .buttons = buttons,
        .block = reg.block,
        .flex = reg.flex,
        .grid = reg.grid,
        .spare = NEW(struct solver_frame),
    }));
    reg = solver_registry_with_guarded_configured_factory(reg, drivers_buttons_active, buttons,
                                                          drivers_button_query, query);
    return core_layout_driver_new(reg, buttons);
}

// drivers.rs:144-157
struct layout_driver *drivers_driver_all_without_inline(void) {
    // `FlexMode::Full.factory(false)` is the measured flex factory.
    struct solver_factory flex = {layout_flex_measured_flex_factory};
    struct core_layout_driver driver = drivers_measured(flex.call);
    return BOX(core_layout_driver_as_layout_driver(BOX(driver)));
}

// engine/core-plan/src/paint/concentric.rs
#include "../core-plan.h"

// concentric.rs:12-12
static const struct f32_x2_x4 SQUARE = {};

// concentric.rs:29-29
static const struct concentric_following FOLLOWING = {
    .resolve = concentric_resolve,
    .refresh = concentric_refresh,
};

// concentric.rs:39-42
// The corners that follow the box around: the operation that sets one holds the code.
void concentric_concentric_follow(struct concentric_concentric *self, uint8_t corner) {
    self->corners |= (uint8_t)(1u << corner);
    self->code = &FOLLOWING;
}

// concentric.rs:47-56
// Give the corners that follow the box around their radii. Returns the code if there are any.
const struct concentric_following *paint_inputs_round(struct paint_inputs *self,
                                                      const struct core_plan_paint_reader *core,
                                                      struct u32_option (*declared)(void *context,
                                                                                    struct slot_id),
                                                      void *context, const struct text_node *row) {
    const struct concentric_following *code = self->concentric.code;
    if (!code)
        return nullptr;
    self->corners = code->resolve(core, declared, context, row, self);
    return code;
}

// The paint of the box `id`, whose site `declared` gives, at the size of its frame.
static struct paint_inputs_option box_paint(const struct core_plan_paint_reader *core,
                                            struct u32_option (*declared)(void *context, struct slot_id),
                                            void *context, struct slot_id id, const struct text_node *row,
                                            struct f32_x2 size) {
    struct u32_option site = declared(context, id);
    if (!site.some)
        return (struct paint_inputs_option){};
    return core_plan_paint_reader_paint(core, site.value, row, size);
}

// The state of one refresh, for the test that keeps each box.
struct refresh_state {
    const struct core_plan_paint_reader *core;
    struct u32_option (*declared)(void *context, struct slot_id);
    void *declared_context;
    struct f32_x2_x4_option (*shown)(void *context, struct slot_id);
    void *shown_context;
    struct reader_projection reader;
    // Null when the caller does not want the changed rows.
    struct text_node_list *changed;
};

static bool changed_has(struct text_node_list changed, struct slot_id id) {
    EACH (row, changed) {
        if (slot_id_equal(row->id, id))
            return true;
    }
    return false;
}

static int text_node_order_by_id(const void *a, const void *b) {
    return slot_id_compare(((const struct text_node *)a)->id, ((const struct text_node *)b)->id);
}

static bool refresh_keeps_box(struct refresh_state *state, struct slot_id id) {
    struct text_node_option found = reader_projection_get(&state->reader, id);
    if (!found.some)
        return false;
    struct text_node row = found.value;
    struct f32_x4 frame = core_session_host_frame(core_plan_paint_reader_deref(state->core), &row);
    struct paint_inputs_option paint_option = box_paint(state->core, state->declared, state->declared_context,
                                                        id, &row, (struct f32_x2){frame.at[2], frame.at[3]});
    if (!paint_option.some)
        return false;
    struct paint_inputs paint = paint_option.value;
    bool follows =
        paint_inputs_round(&paint, state->core, state->declared, state->declared_context, &row) != nullptr;
    struct f32_x2_x4_option last = state->shown(state->shown_context, id);
    bool differs = last.some && !f32_x2_x4_equal(&last.value, &paint.corners);
    if (follows && differs && !changed_has(*state->changed, id))
        PUSH(state->changed, row);
    return follows;
}

// concentric.rs:59-90
void concentric_refresh(const struct core_plan_paint_reader *core,
                        struct u32_option (*declared)(void *context, struct slot_id), void *declared_context,
                        struct f32_x2_x4_option (*shown)(void *context, struct slot_id), void *shown_context,
                        struct slot_id_list *boxes, struct text_node_list *changed) {
    struct refresh_state state = {
        .core = core,
        .declared = declared,
        .declared_context = declared_context,
        .shown = shown,
        .shown_context = shown_context,
        .reader = core_session_reader(core_plan_paint_reader_deref(core)),
        .changed = changed,
    };
    SORT(boxes, slot_id_order);
    DEDUP(boxes, slot_id_order);
    if (!changed) {
        RETAIN(id, boxes, reader_projection_get(&state.reader, *id).some);
        return;
    }
    RETAIN(id, boxes, refresh_keeps_box(&state, *id));
    SORT(changed, text_node_order_by_id);
}

// The row around `row` in the layout, if it has a parent.
static struct text_node_option around(const struct core_plan_paint_reader *core,
                                      const struct text_node *row) {
    if (!row->layout.some || !row->layout.value.parent.some)
        return (struct text_node_option){};
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    return reader_projection_get(&reader, row->layout.value.parent.value);
}

// concentric.rs:94-132
// The nearest box around with a round corner decides every corner. Until then
// `input.corners` has the least radii. Transforms and scroll positions do not count.
struct f32_x2_x4 concentric_resolve(const struct core_plan_paint_reader *core,
                                    struct u32_option (*declared)(void *context, struct slot_id),
                                    void *context, const struct text_node *row,
                                    const struct paint_inputs *input) {
    struct f32_x4 frame = core_session_host_frame(core_plan_paint_reader_deref(core), row);
    float left = frame.at[0], top = frame.at[1], width = frame.at[2], height = frame.at[3];
    struct f32_x2_x4 out = input->corners;
    struct text_node_option next = around(core, row);
    while (next.some) {
        struct text_node outer = next.value;
        struct f32_x4 outer_frame = core_session_host_frame(core_plan_paint_reader_deref(core), &outer);
        float x = outer_frame.at[0], y = outer_frame.at[1], w = outer_frame.at[2], h = outer_frame.at[3];
        struct f32_x2_x4 corners = SQUARE;
        struct paint_inputs_option paint =
            box_paint(core, declared, context, outer.id, &outer, (struct f32_x2){w, h});
        if (paint.some) {
            paint_inputs_round(&paint.value, core, declared, context, &outer);
            corners = concentric_fitted(paint.value.corners, (struct f32_x2){w, h});
        }
        if (!f32_x2_x4_equal(&corners, &SQUARE)) {
            float right = w - left - width, bottom = h - top - height;
            float distances[4][2] = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
            for (uint32_t i = 0; i < 4; i++) {
                // A corner that does not follow keeps its radii.
                if ((input->concentric.corners & (1u << i)) == 0)
                    continue;
                float inner[2];
                for (uint32_t a = 0; a < 2; a++)
                    inner[a] = corners.at[i].at[a] - fabsf(distances[i][a]);
                // A corner without one of its radii is square.
                if (inner[0] > 0.f && inner[1] > 0.f)
                    out.at[i] =
                        (struct f32_x2){fmaxf(inner[0], out.at[i].at[0]), fmaxf(inner[1], out.at[i].at[1])};
            }
            break;
        }
        left += x;
        top += y;
        next = around(core, &outer);
    }
    return out;
}

// concentric.rs:135-148
// Corners that would overlap along a side shrink together (CSS Backgrounds 3 §5.5).
struct f32_x2_x4 concentric_fitted(struct f32_x2_x4 corners, struct f32_x2 arg1) {
    float width = arg1.at[0], height = arg1.at[1];
    const struct f32_x2 tl = corners.at[0], tr = corners.at[1], br = corners.at[2], bl = corners.at[3];
    const float sides[4][2] = {
        {width, tl.at[0] + tr.at[0]},
        {width, bl.at[0] + br.at[0]},
        {height, tl.at[1] + bl.at[1]},
        {height, tr.at[1] + br.at[1]},
    };
    float scale = 1.f;
    for (uint32_t i = 0; i < 4; i++) {
        if (sides[i][1] > sides[i][0])
            scale = fminf(scale, sides[i][0] / sides[i][1]);
    }
    for (uint32_t i = 0; i < 4; i++) {
        for (uint32_t a = 0; a < 2; a++)
            corners.at[i].at[a] = corners.at[i].at[a] * scale;
    }
    return corners;
}

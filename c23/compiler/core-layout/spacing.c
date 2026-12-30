// engine/core-layout/src/spacing.rs
#include "core-layout.h"

// spacing.rs:9-9
#if EXACT_MACOS
#define FACE MACOS
#else
#define FACE SPACING_IOS
#endif

static struct spacing_edge_x2 spacing_text_edges(const struct node_meta *meta);
static bool core_layout_driver_take_space(struct core_layout_driver *self, struct slot_id id,
                                          struct f32_x2 points, struct core_fault *error);

#include <stdckdint.h>

// The layout tree of the driver's job.
static struct simple_tree *spacing_tree(struct core_layout_driver *self) {
    return layout_job_tree(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)));
}

// `self.nodes.find(&slot_key(id))`
static struct node_meta *spacing_meta(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

// Float to `i32` as Rust's `as` does: truncation, saturating at both ends, NaN is 0.
static int32_t spacing_saturate(float n) {
    if (n != n)
        return 0;
    if (n >= 2147483648.0f)
        return INT32_MAX;
    if (n <= -2147483648.0f)
        return INT32_MIN;
    return (int32_t)n;
}

#if EXACT_APPLE
// spacing.rs:21-26
struct value_style_value_x2 spacing_gaps(struct value_style_value_x2 gap) {
    for (uint32_t i = 0; i < 2; i++)
        if (gap.at[i].kind == VALUE_STYLE_VALUE_KEYWORD)
            gap.at[i] = (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS,
                                                   .points = float_bits(BETWEEN_BOXES)};
    return gap;
}

// spacing.rs:29-46
struct value_style_value_option spacing_longer(struct value_style_value margin, float points) {
    // `f32::round` is not in `core`.
    float half = points < 0.0f ? -0.5f : 0.5f;
    // The sum in 1/64 px, `None` when it overflows.
    struct i32_option units_out = {};
    int32_t delta = spacing_saturate(points * 64.0f + half);
    struct value_style_value_option out = {};
    switch (margin.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        out = (struct value_style_value_option){
            true,
            {.kind = VALUE_STYLE_VALUE_POINTS, .points = float_bits((float)margin.length / 64.0f + points)}};
        break;
    case VALUE_STYLE_VALUE_POINTS:
        out = (struct value_style_value_option){
            true,
            {.kind = VALUE_STYLE_VALUE_POINTS, .points = float_bits(bits_float(margin.points) + points)}};
        break;
    case VALUE_STYLE_VALUE_PERCENT:
        out = (struct value_style_value_option){
            true, {.kind = VALUE_STYLE_VALUE_CALC, .calc = {delta, margin.percent}}};
        break;
    case VALUE_STYLE_VALUE_CALC:
        if (ckd_add(&units_out.value, margin.calc.length, delta))
            return out;
        units_out.some = true;
        margin.calc.length = units_out.value;
        out = (struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_CALC, .calc = margin.calc}};
        break;
    default:
        break;
    }
    return out;
}

// spacing.rs:48-54
bool spacing_zero(struct value_style_value length) {
    switch (length.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        return length.length == 0;
    case VALUE_STYLE_VALUE_PERCENT:
        return length.percent == 0;
    case VALUE_STYLE_VALUE_POINTS:
        return bits_float(length.points) == 0.0f;
    default:
        return false;
    }
}

// spacing.rs:58-64
struct bool_x2 spacing_open(const struct node_meta *meta) {
    const struct computed_style *style = meta->style;
    struct value_style_value_x2 min = style->limits.at[0];
    struct value_style_value_x2 max = style->limits.at[1];
    bool high = style->height.kind != VALUE_STYLE_VALUE_AUTO || min.at[1].kind != VALUE_STYLE_VALUE_AUTO
                || max.at[1].kind != VALUE_STYLE_VALUE_AUTO;
    struct f32_x4 border = computed_style_painted_border(style);
    struct bool_x2 open = {};
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t side = i * 2;
        open.at[i] = !high && spacing_zero(style->padding.at[side]) && border.at[side] == 0.0f;
    }
    return open;
}

// spacing.rs:67-77
// What text shows the box above it and the box below it.
static struct spacing_edge_x2 spacing_text_edges(const struct node_meta *meta) {
    const struct computed_style *style = meta->style;
    struct spacing_edge_x2 edges = {};
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t side = i * 2;
        float size = text_presentation_size(style->text, style->font_size);
        struct f32_option_x2 lines = computed_style_system_lines(style);
        // `text-box-trim` takes the leading off the first line's top and the last one's bottom.
        bool trimmed =
            (typography_rows_text_box_trim(computed_style_typography(style)) & (uint8_t)(side > 1 ? side : 1))
            != 0;
        struct f32_option laid = lines.at[1];
        if (trimmed)
            laid = (struct f32_option){};
        edges.at[i] = (struct spacing_edge){.kind = SPACING_EDGE_TEXT, .text = {size, lines.at[0], laid}};
    }
    return edges;
}

// spacing.rs:81-86
bool spacing_stack(const struct node_meta *meta) {
    return meta->kind == LAYOUT_KIND_CONTAINER && meta->style->display == VALUE_DISPLAY_FLEX
           && meta->style->wrap == 0;
}

// spacing.rs:90-103
struct slot_id_node_meta_ref_pair_list core_layout_driver_stacked(struct core_layout_driver *self,
                                                                  const struct node_meta *meta) {
    struct slot_id_node_meta_ref_pair_list out = {};
    struct node_key_list children = {};
    if (meta->key.some)
        children = simple_tree_children(spacing_tree(self), meta->key.value);
    EACH (child, children) {
        const struct style_box_style *solved = simple_tree_style(spacing_tree(self), *child);
        bool out_of_flow = solved->display == STYLE_DISPLAY_NONE
                           || solved->position == STYLE_POSITION_ABSOLUTE
                           || solved->position == STYLE_POSITION_FIXED;
        if (out_of_flow)
            continue;
        struct slot_id_option id = layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(*child));
        if (!id.some)
            continue;
        struct node_meta *child_meta = spacing_meta(self, id.value);
        if (!child_meta)
            continue;
        PUSH(&out, ((struct slot_id_node_meta_ref_pair){id.value, child_meta}));
    }
    return out;
}

// spacing.rs:107-137
struct spacing_edge_x2 core_layout_driver_edges(struct core_layout_driver *self, const struct node_meta *meta,
                                                bool down) {
    struct spacing_edge_x2 edges = {};
    if (meta->kind == LAYOUT_KIND_TEXT || meta->kind == LAYOUT_KIND_ABSENT_TEXT) {
        edges = spacing_text_edges(meta);
    } else if (spacing_stack(meta) && (spacing_open(meta).at[0] || spacing_open(meta).at[1])
               && !(down && computed_style_grow(meta->style) > 0.0f)) {
        enum value_flex_direction direction = meta->style->flex_direction;
        bool row = direction == VALUE_FLEX_DIRECTION_ROW || direction == VALUE_FLEX_DIRECTION_ROW_REVERSE;
        struct slot_id_node_meta_ref_pair_list boxes = core_layout_driver_stacked(self, meta);
        // The edges of one child: its own edges, or a box where its margin is not zero.
        struct spacing_edge_x2 shown = {};
        bool has_shown = false;
        if (row) {
            for (uint32_t i = 0; i < boxes.count; i++) {
                struct spacing_edge_x2 child = core_layout_driver_edges(self, boxes.at[i].second, !row);
                struct spacing_edge_x2 inside = {};
                for (uint32_t end = 0; end < 2; end++)
                    inside.at[end] = spacing_zero(boxes.at[i].second->style->margin.at[2 * end])
                                         ? child.at[end]
                                         : (struct spacing_edge){};
                if (!has_shown) {
                    shown = inside;
                    has_shown = true;
                } else {
                    for (uint32_t end = 0; end < 2; end++)
                        shown.at[end] = spacing_edge_beside(shown.at[end], inside.at[end]);
                }
            }
        } else if (boxes.count) {
            struct slot_id_node_meta_ref_pair *first_box = &boxes.at[0];
            struct slot_id_node_meta_ref_pair *last_box = &boxes.at[boxes.count - 1];
            struct spacing_edge_x2 first = {}, last = {};
            struct spacing_edge_x2 first_child = core_layout_driver_edges(self, first_box->second, !row);
            for (uint32_t end = 0; end < 2; end++)
                first.at[end] = spacing_zero(first_box->second->style->margin.at[2 * end])
                                    ? first_child.at[end]
                                    : (struct spacing_edge){};
            last = first;
            if (boxes.count > 1) {
                struct spacing_edge_x2 last_child = core_layout_driver_edges(self, last_box->second, !row);
                for (uint32_t end = 0; end < 2; end++)
                    last.at[end] = spacing_zero(last_box->second->style->margin.at[2 * end])
                                       ? last_child.at[end]
                                       : (struct spacing_edge){};
            }
            if (direction == VALUE_FLEX_DIRECTION_COLUMN_REVERSE) {
                shown.at[0] = last.at[0];
                shown.at[1] = first.at[1];
            } else {
                shown.at[0] = first.at[0];
                shown.at[1] = last.at[1];
            }
            has_shown = true;
        }
        if (has_shown)
            edges = shown;
    }
    struct bool_x2 open = spacing_open(meta);
    struct spacing_edge_x2 out = {};
    for (uint32_t end = 0; end < 2; end++)
        out.at[end] = open.at[end] ? edges.at[end] : (struct spacing_edge){};
    return out;
}

// spacing.rs:141-155
void core_layout_driver_mark_spacing(struct core_layout_driver *self, struct slot_id id) {
    struct slot_id_option next = {true, id};
    while (next.some) {
        struct slot_id at = next.value;
        struct node_meta *meta = spacing_meta(self, at);
        if (!meta)
            return;
        if (computed_style_system_gap(meta->style)) {
            if (!self->spacing)
                self->spacing = NEW(struct spacing_spacing);
            slot_id_set_add(&self->spacing->stale, at);
        } else if (!self->spacing) {
            return;
        }
        bool open_side = spacing_open(meta).at[0] || spacing_open(meta).at[1];
        bool through = slot_id_equal(at, id) || (spacing_stack(meta) && open_side);
        next = through ? meta->parent : (struct slot_id_option){};
    }
}

// spacing.rs:169-181
// The style that the solver gets for a box in such a column.
struct computed_style *core_layout_driver_spaced(struct core_layout_driver *self, struct slot_id id,
                                                 struct computed_style *style) {
    struct f32_x2_option taken = {};
    if (self->spacing && slot_id_f32_x2_map_has(self->spacing->taken, id))
        taken = (struct f32_x2_option){true, *slot_id_f32_x2_map_get(self->spacing->taken, id)};
    if (!taken.some)
        return style;
    float above = taken.value.at[0], below = taken.value.at[1];
    OWN(&style, computed_style_clone(style));
    for (uint32_t side = 0; side < 2; side++) {
        float points = side == 0 ? above : below;
        uint32_t edge = side * 2;
        if (points != 0.0f) {
            struct value_style_value_option longer = spacing_longer(style->margin.at[edge], points);
            if (longer.some)
                style->margin.at[edge] = longer.value;
        }
    }
    return style;
}

// spacing.rs:184-199
// Hold the points that a box takes above and below its margins, and lay it out with them.
static bool core_layout_driver_take_space(struct core_layout_driver *self, struct slot_id id,
                                          struct f32_x2 points, struct core_fault *error) {
    struct f32_x2_option new_points = {};
    if (points.at[0] != 0.0f || points.at[1] != 0.0f)
        new_points = (struct f32_x2_option){true, points};
    struct f32_x2_option old = {};
    if (new_points.some) {
        struct f32_x2 *prev = slot_id_f32_x2_map_get(self->spacing->taken, id);
        if (prev)
            old = (struct f32_x2_option){true, *prev};
        slot_id_f32_x2_map_put(&self->spacing->taken, id, points);
    } else {
        struct f32_x2 removed = {};
        if (slot_id_f32_x2_map_remove(&self->spacing->taken, id, &removed))
            old = (struct f32_x2_option){true, removed};
    }
    bool differs = old.some != new_points.some || (old.some && !f32_x2_option_equal(old, new_points));
    if (differs && self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_SPACED, .spaced = {id, old}});
    // A box that was styled since the last flush lost its distance with its old style.
    if (old.some || new_points.some) {
        bool restyled = false;
        TRY(core_layout_driver_restyle_slot(self, id, &restyled, error));
    }
    return true;
}

// spacing.rs:201-207
void core_layout_driver_unmount_spacing(struct core_layout_driver *self, struct slot_id id) {
    core_layout_driver_mark_spacing(self, id);
    struct f32_x2_option taken = {};
    if (self->spacing) {
        struct f32_x2 removed = {};
        if (slot_id_f32_x2_map_remove(&self->spacing->taken, id, &removed))
            taken = (struct f32_x2_option){true, removed};
    }
    if (taken.some && self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_SPACED, .spaced = {id, taken}});
}

// spacing.rs:210-271
// Give the boxes of each changed column their distances.
bool core_layout_driver_space_columns(struct core_layout_driver *self, const struct text_source *text,
                                      struct layout_checkpoints *slices, struct core_fault *error) {
    if (!self->spacing)
        return true;
    struct slot_id_set stale = TAKE(&self->spacing->stale);
    float scale = text_source_pixels(text);
    EACH (column, stale) {
        struct node_meta *meta = spacing_meta(self, *column);
        if (!meta || !meta->key.some)
            continue;
        struct node_key key = meta->key.value;
        enum value_flex_direction direction = meta->style->flex_direction;
        bool spaced =
            computed_style_system_gap(meta->style)
            && (direction == VALUE_FLEX_DIRECTION_COLUMN || direction == VALUE_FLEX_DIRECTION_COLUMN_REVERSE);
        struct node_key_list children = COPY(simple_tree_children(spacing_tree(self), key));
        if (direction == VALUE_FLEX_DIRECTION_COLUMN_REVERSE)
            REVERSE(&children);
        // The box above, its lower edge and what it takes so far.
        bool has_above = false;
        struct slot_id above_id = {};
        struct spacing_edge above_edge = {};
        struct f32_x2 above_taken = {};
        EACH (child, children) {
            layout_checkpoints_charge(slices);
            const struct style_box_style *solved = simple_tree_style(spacing_tree(self), *child);
            bool out_of_flow = solved->display == STYLE_DISPLAY_NONE
                               || solved->position == STYLE_POSITION_ABSOLUTE
                               || solved->position == STYLE_POSITION_FIXED;
            struct slot_id_option id =
                layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(*child));
            if (!id.some)
                continue;
            struct node_meta *child_meta = spacing_meta(self, id.value);
            if (!child_meta || out_of_flow) {
                TRY(core_layout_driver_take_space(self, id.value, (struct f32_x2){}, error));
                continue;
            }
            struct spacing_edge_x2 edges = core_layout_driver_edges(self, child_meta, true);
            struct spacing_edge top = edges.at[0], bottom = edges.at[1];
            struct value_style_value margin = child_meta->style->margin.at[0];
            struct f32_x2 taken = {};
            if (has_above) {
                struct f32_x2 given = above_taken;
                if (spaced) {
                    float inside = spacing_face_half_leading(FACE, above_edge, scale)
                                   + spacing_face_half_leading(FACE, top, scale);
                    float rest = spacing_face_distance(FACE, above_edge, top, scale) - inside - BETWEEN_BOXES;
                    // An `auto` margin takes the free space: the other box gives the rest.
                    if (spacing_longer(margin, rest).some)
                        taken.at[0] = rest;
                    else
                        given.at[1] = rest;
                }
                TRY(core_layout_driver_take_space(self, above_id, given, error));
            }
            has_above = true;
            above_id = id.value;
            above_edge = bottom;
            above_taken = taken;
        }
        if (has_above)
            TRY(core_layout_driver_take_space(self, above_id, above_taken, error));
    }
    return true;
}
#endif

// engine/core-layout/src/aside.rs
#include "core-layout.h"

static bool core_layout_driver_placed_from_outside(struct core_layout_driver *self, struct slot_id page,
                                                   struct slot_id id);
static bool core_layout_driver_fits_content(struct core_layout_driver *self, struct slot_id page);
static struct layout_point_layout_size_pair_option core_layout_driver_held_box(
    struct core_layout_driver *self, struct slot_id id);

// The record of a slot, or null when there is none.
static const struct node_meta *aside_meta(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

// The parent of a slot's box, from its record; none when there is no record.
static struct slot_id_option aside_parent(struct core_layout_driver *self, struct slot_id id) {
    const struct node_meta *meta = aside_meta(self, id);
    return meta ? meta->parent : (struct slot_id_option){};
}

// The solvers' tree that the driver's job holds.
static struct simple_tree *aside_tree(struct core_layout_driver *self) {
    return layout_job_tree(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)));
}

static bool aside_held(struct core_layout_driver *self, struct slot_id id) {
    EACH (held, self->asides)
        if (slot_id_equal(held->id, id))
            return true;
    return false;
}

static const struct aside *aside_of(struct core_layout_driver *self, struct slot_id id) {
    EACH (held, self->asides)
        if (slot_id_equal(held->id, id))
            return held;
    return nullptr;
}

// aside.rs:21-66
bool core_layout_driver_apply_aside(struct core_layout_driver *self, struct slot_id page, bool aside,
                                    struct core_fault *error) {
    if (aside == aside_held(self, page))
        return true;
    struct aside_list before = aside_list_clone(self->asides);
    struct slot_id_list boxes = {};
    if (aside) {
        PUSH(&boxes, page);
        EACH (id, self->abs_nodes)
            if (core_layout_driver_placed_from_outside(self, page, *id) && !aside_held(self, *id))
                PUSH(&boxes, *id);
        bool fits = core_layout_driver_fits_content(self, page);
        EACH (id, boxes) {
            struct layout_point_layout_size_pair_option held = core_layout_driver_held_box(self, *id);
            struct length_value_x2 room = {};
            if (held.some && slot_id_equal(*id, page)) {
                struct layout_size *size = &held.value.second;
                if (layout_unit_compare(size->height, LAYOUT_UNIT_ZERO) == 0)
                    room = core_layout_driver_room(self, page, held.value.first);
                else if (fits)
                    size->height = LAYOUT_UNIT_ZERO;
            }
            PUSH(&self->asides, {*id, page, held, room});
        }
    } else {
        EACH (held, self->asides)
            if (slot_id_equal(held->page, page))
                PUSH(&boxes, held->id);
        RETAIN(held, &self->asides, !slot_id_equal(held->page, page));
    }
    if (self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_ASIDES, .asides = before});
    EACH (id, boxes) {
        bool restyled = false;
        TRY(core_layout_driver_restyle_slot(self, *id, &restyled, error));
#if EXACT_APPLE
        core_layout_driver_mark_spacing(self, *id);
#endif
    }
    return true;
}

// aside.rs:68-75
void core_layout_driver_forget_aside(struct core_layout_driver *self, struct slot_id id) {
    if (!aside_held(self, id))
        return;
    if (self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){DRIVER_UNDO_ASIDES, .asides = aside_list_clone(self->asides)});
    RETAIN(held, &self->asides, !slot_id_equal(held->id, id));
}

// aside.rs:78-94
// Whether the containing block of `id`, a box in `page`, is outside.
static bool core_layout_driver_placed_from_outside(struct core_layout_driver *self, struct slot_id page,
                                                   struct slot_id id) {
    const struct node_meta *above = aside_meta(self, id);
    if (!above)
        return false;
    struct node_key_option placed = core_layout_driver_placement_past_tables(self, above).first;
    while (above->parent.some && !node_meta_viewport(above).some) {
        struct slot_id parent = above->parent.value;
        const struct node_meta *next = aside_meta(self, parent);
        if (!next || node_key_option_equal(next->key, placed))
            return false;
        if (slot_id_equal(parent, page))
            return true;
        above = next;
    }
    return false;
}

// aside.rs:98-116
// Whether a page is as high as its content, and can grow with what arrives in it. In a small
// outlet its automatic minimum height keeps it from shrinking.
static bool core_layout_driver_fits_content(struct core_layout_driver *self, struct slot_id page) {
    struct node_key_option key = core_layout_driver_key_of(self, page);
    if (!key.some)
        return false;
    struct simple_tree *tree = aside_tree(self);
    struct node_key_option around = simple_tree_parent(tree, key.value);
    if (!around.some)
        return false;
    const struct style_box_style *style = simple_tree_style(tree, key.value);
    const struct style_box_style *outer = simple_tree_style(tree, around.value);
    bool stacked =
        outer->display == STYLE_DISPLAY_BLOCK
        || (outer->display == STYLE_DISPLAY_FLEX && style_flex_direction_is_column(outer->flex_direction));
    return style->size.at[1].kind == LENGTH_VALUE_AUTO && style->min_size.at[1].kind == LENGTH_VALUE_AUTO
           && style->max_size.at[1].kind == LENGTH_VALUE_AUTO && style->flex_basis.kind == LENGTH_VALUE_AUTO
           && style->flex_grow == 0.f && !style_box_style_is_scroll_container(style) && stacked;
}

// aside.rs:120-141
// The space from a place in a page to the end of the containing block that the page has for its
// absolute boxes, if that is an element.
struct length_value_x2 core_layout_driver_room(struct core_layout_driver *self, struct slot_id page,
                                               struct layout_point at) {
    struct simple_tree *tree = aside_tree(self);
    struct slot_id_option above = aside_parent(self, page);
    while (above.some) {
        struct node_key_option key = core_layout_driver_key_of(self, above.value);
        if (!key.some)
            break;
        const struct style_box_style *style = simple_tree_style(tree, key.value);
        if (style_box_style_contains_positioned(style, STYLE_POSITION_ABSOLUTE)) {
            struct layout_point_layout_size_pair_option held = core_layout_driver_held_box(self, above.value);
            if (!held.some)
                return (struct length_value_x2){};
            struct layout_point start = held.value.first;
            struct layout_size size = held.value.second;
            struct layout_unit right =
                layout_unit_sub_sub(layout_unit_add_add(start.x, size.width), style->border.right);
            struct layout_unit bottom =
                layout_unit_sub_sub(layout_unit_add_add(start.y, size.height), style->border.bottom);
            return (struct length_value_x2){
                {aside_px(layout_unit_sub_sub(right, at.x)), aside_px(layout_unit_sub_sub(bottom, at.y))}};
        }
        above = aside_parent(self, above.value);
    }
    return (struct length_value_x2){};
}

// aside.rs:144-163
// Where a fixed box has to stand to cover this one, and its size.
static struct layout_point_layout_size_pair_option core_layout_driver_held_box(
    struct core_layout_driver *self, struct slot_id id) {
    const struct node_meta *meta = aside_meta(self, id);
    if (!meta || !meta->participates)
        return (struct layout_point_layout_size_pair_option){};
    struct node_key_option_layout_point_pair walk = core_layout_driver_placement_past_tables(self, meta);
    struct node_key_option parent = walk.first;
    struct layout_point at = walk.second;
    // The walk ends at a viewport, also at one that this turn has removed.
    while (parent.some) {
        struct slot_id_option above_slot =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(parent.value));
        const struct node_meta *above = above_slot.some ? aside_meta(self, above_slot.value) : nullptr;
        if (!above)
            break;
        const struct style_box_style *style = simple_tree_style(aside_tree(self), parent.value);
        if (style->contains_fixed) {
            at.x = layout_unit_sub_sub(at.x, style->border.left);
            at.y = layout_unit_sub_sub(at.y, style->border.top);
            break;
        }
        struct node_key_option_layout_point_pair step = core_layout_driver_placement_past_tables(self, above);
        at.x = layout_unit_add_add(at.x, step.second.x);
        at.y = layout_unit_add_add(at.y, step.second.y);
        parent = step.first;
    }
    return (struct layout_point_layout_size_pair_option){true, {at, meta->size}};
}

// aside.rs:166-190
// The page becomes a fixed box: an absolute one would still extend a scroller around it.
void core_layout_driver_stand_aside(struct core_layout_driver *self, struct slot_id id,
                                    struct style_box_style *out) {
    const struct aside *entry = aside_of(self, id);
    if (!entry)
        return;
    out->position = STYLE_POSITION_FIXED;
    if (!entry->held.some) {
        out->inset.at[0] = (struct length_value){};
        out->inset.at[1] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f};
        out->inset.at[2] = (struct length_value){};
        out->inset.at[3] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f};
        if (out->size.at[1].kind == LENGTH_VALUE_AUTO && out->min_size.at[1].kind == LENGTH_VALUE_AUTO)
            out->min_size.at[1] = (struct length_value){.kind = LENGTH_VALUE_PERCENT, .percent = 1.f};
        return;
    }
    struct layout_point at = entry->held.value.first;
    struct layout_size size = entry->held.value.second;
    out->inset.at[0] = aside_px(at.y);
    out->inset.at[1] = (struct length_value){};
    out->inset.at[2] = (struct length_value){};
    out->inset.at[3] = aside_px(at.x);
    for (uint32_t side = 0; side < 4; side++)
        out->margin.at[side] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f};
    out->box_sizing = STYLE_BOX_SIZING_BORDER_BOX;
    struct layout_unit held_size[2] = {size.width, size.height};
    for (uint32_t axis = 0; axis < 2; axis++) {
        if (layout_unit_compare(held_size[axis], LAYOUT_UNIT_ZERO) > 0) {
            out->size.at[axis] = aside_px(held_size[axis]);
            out->min_size.at[axis] = (struct length_value){};
            out->max_size.at[axis] = (struct length_value){};
        } else if (entry->room.at[axis].kind != LENGTH_VALUE_AUTO) {
            out->min_size.at[axis] = entry->room.at[axis];
        }
    }
}

// aside.rs:193-195
struct length_value aside_px(struct layout_unit units) {
    return (struct length_value){.kind = LENGTH_VALUE_PX, .px = (float)layout_unit_raw(units) / 64.f};
}

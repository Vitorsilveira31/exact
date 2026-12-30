// engine/core-layout/src/observations.rs
#include "core-layout.h"

static bool core_layout_driver_expansion_at(struct core_layout_driver *self, const struct observations *state,
                                            struct slot_id id, struct expansion old,
                                            struct owner_block_i64_i64_triple_option alloc,
                                            struct expansion *out, struct core_fault *error);

// The edges of each axis, as the two physical edges that bound it.
static const size_t AXIS_EDGES[2][2] = {{3, 1}, {0, 2}};

// A flush's change to one slot: its new expansion, if any, and the depths it reads.
struct observations_change {
    struct slot_id id;
    struct expansion_option expansion;
    struct depths_option depth;
};
LIST(observations_change_list, struct observations_change);

static struct layout_job *observations_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static const struct calc_table *observations_calc(struct core_layout_driver *self) {
    return simple_tree_calc_table(layout_job_tree(observations_job(self)));
}

static int32_t not_below_zero(int32_t v) {
    return v > 0 ? v : 0;
}

static int64_t clamp_between(int64_t v, int64_t low, int64_t high) {
    return v < low ? low : v > high ? high : v;
}

static bool edges_all_zero(struct i32_x4 by) {
    for (size_t i = 0; i < 4; i++)
        if (by.at[i])
            return false;
    return true;
}

// The room a list credits beside one side: its gap, limited to what the side leaves above the floor.
static int32_t observations_credit(int64_t gap, int32_t side, int32_t grouped_floor) {
    return (int32_t)clamp_between(gap, 0, not_below_zero(side - grouped_floor));
}

// `raw_px` of expand_box: the pixels of a length at its basis, never negative.
static bool expand_box_px(struct length_value len, struct layout_unit_option basis,
                          const struct calc_table *calc, int32_t *out, struct core_fault *error) {
    struct layout_unit_option resolved = {};
    enum unit_diagnostic diagnostic = {};
    if (!resolve_length(len, basis, calc, &resolved, &diagnostic)) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    *out = not_below_zero(resolved.some ? layout_unit_raw(resolved.value) : 0);
    return true;
}

// observations.rs:565-699
bool core_layout_driver_refresh_observations(struct core_layout_driver *self,
                                             struct layout_checkpoints *slices,
                                             struct slot_id_list *dirty_emit, struct slot_id_u8_map *released,
                                             bool _last_pass, bool *out, struct core_fault *error) {
    const struct observations *state = self->observations;
    if (!state
        || !(state->expansions.count || state->readers.count || state->card_ports.count
             || state->readable_lists.count)) {
        *out = false;
        return true;
    }
    struct observations_change_list changed = {};
    struct allocation_cache cache = {};
    cache.cache_ancestors = state->expansions.count + state->readers.count + state->card_ports.count > 1;
    EACH (e, state->expansions) {
        layout_checkpoints_charge(slices);
        struct owner_block_i64_i64_triple_option_padding_path_pair located =
            core_layout_driver_allocation(self, state, e->key, &cache, slices);
        struct owner_block_i64_i64_triple_option alloc = located.first;
        struct owner_block_i64_i64_triple_option local = padding_path_resolve(located.second, alloc);
        struct expansion next = {};
        TRY(core_layout_driver_expansion_at(self, state, e->key, e->value, local, &next, error));
        // If crediting padding moves the edge clear and releasing it
        // restores contact, keep that padding in flow. The retry belongs
        // to this flush only. Preserve the decision while contact lasts.
        if (!i32_x4_equal(&e->value.by, &next.by) || e->value.whole != 0) {
            for (int i = 0; i < 4; i++) {
                uint8_t bit = (uint8_t)(1u << i);
                if (next.by.at[i] > 0) {
                    uint8_t *released_bits = slot_id_u8_map_get(*released, e->key);
                    next.whole |= (uint8_t)(bit & (e->value.whole | (released_bits ? *released_bits : 0)));
                } else if (e->value.by.at[i] > 0) {
                    *slot_id_u8_map_entry(released, e->key, nullptr) |= bit;
                }
            }
        }
        struct depths_option depth = core_layout_driver_changed_depth(self, state, e->key, alloc, local);
        if (!expansion_equal(&e->value, &next) || depth.some)
            PUSH(&changed, ((struct observations_change){e->key, {true, next}, depth}));
    }
    EACH (r, state->readers) {
        layout_checkpoints_charge(slices);
        if (slot_id_expansion_map_has(state->expansions, r->key))
            continue;
        struct owner_block_i64_i64_triple_option_padding_path_pair located =
            core_layout_driver_allocation(self, state, r->key, &cache, slices);
        struct depths_option depth = core_layout_driver_changed_depth(
            self, state, r->key, located.first, padding_path_resolve(located.second, located.first));
        if (depth.some)
            PUSH(&changed, ((struct observations_change){r->key, {}, depth}));
    }
    struct slot_id_i32_x2_pair_list margins = {};
    EACH (port, state->card_ports) {
        layout_checkpoints_charge(slices);
        struct i32_x2 next = {};
        struct owner_block_i64_i64_triple_option_padding_path_pair located =
            core_layout_driver_allocation(self, state, port->key, &cache, slices);
        struct owner_block_i64_i64_triple_option alloc = located.first;
        if (alloc.some && alloc.value.first.minimum_margins.some
            && alloc.value.first.grouped_card_floor.some) {
            const struct owner_block *owner = &alloc.value.first;
            int64_t x = alloc.value.second;
            int32_t left = owner->minimum_margins.value.at[0];
            int32_t right = owner->minimum_margins.value.at[1];
            int32_t grouped_floor = owner->grouped_card_floor.value;
            int32_t width = layout_unit_raw(layout_pages_pages_node_meta_box_find(
                                                &self->nodes, node_key_slot(core_layout_slot_key(port->key)))
                                                ->size.width);
            int64_t end = (int64_t)owner->size.width - x - width;
            next.at[0] = observations_credit(x, left, grouped_floor);
            next.at[1] = observations_credit(end, right, grouped_floor);
        }
        if (!i32_x2_equal(&port->value, &next))
            PUSH(&margins, ((struct slot_id_i32_x2_pair){port->key, next}));
    }
    // The list can clear a side itself, as its padding does beside a display's cutout.
    struct slot_id_i32_x2_pair_list readable = {};
    EACH (list, state->readable_lists) {
        layout_checkpoints_charge(slices);
        const struct view_regions *view = slot_id_view_regions_map_get(state->views, list->key);
        struct i32_x4 guide = view && view->guide.some ? view->guide.value : (struct i32_x4){};
        struct i32_x4_i32_option_x4_pair_option padding = core_layout_driver_settled_padding(self, list->key);
        struct i32_x4 settled = padding.some ? padding.value.first : (struct i32_x4){};
        int32_t r = guide.at[1], l = guide.at[3];
        int32_t right = settled.at[1], left = settled.at[3];
        struct i32_x2 next = {.at = {not_below_zero(l - left), not_below_zero(r - right)}};
        if (!i32_x2_equal(&list->value, &next))
            PUSH(&readable, ((struct slot_id_i32_x2_pair){list->key, next}));
    }
    bool dirty = margins.count || readable.count;
    if (dirty) {
        OWN(&self->observations, observations_clone(self->observations));
        struct observations *owned = self->observations;
        EACH (m, margins)
            slot_id_i32_x2_map_put(&owned->card_ports, m->first, m->second);
        EACH (x, readable)
            slot_id_i32_x2_map_put(&owned->readable_lists, x->first, x->second);
        TRY(core_layout_driver_refresh_queries(self, slices, error));
    }
    EACH (c, changed) {
        layout_checkpoints_charge(slices);
        OWN(&self->observations, observations_clone(self->observations));
        struct observations *owned = self->observations;
        if (c->expansion.some) {
            struct expansion *stored = slot_id_expansion_map_entry(&owned->expansions, c->id, nullptr);
            struct expansion old = *stored;
            *stored = c->expansion.value;
            // An aligned box moves after flex sizing. Recheck observations
            // in its subtree without invalidating the solver's sizes.
            if (expansion_shift(old) != expansion_shift(c->expansion.value)) {
                PUSH(dirty_emit, c->id);
                dirty = true;
                if (!c->depth.some)
                    continue;
            }
        }
        // Only report an edge the reader actually consumed. Wrapping can
        // change its right overlap even when only the top drove its width.
        struct i32_x5 before = {}, after = {};
        bool reported = false;
        if (c->depth.some) {
            after = c->depth.value.insets;
            const struct depths *previous = slot_id_depths_map_get(owned->readers, c->id);
            if (previous) {
                before = previous->insets;
                reported = _last_pass;
            }
            slot_id_depths_map_put(&owned->readers, c->id, c->depth.value);
        }
        self->inset_changes.reads = 0;
        bool restyled = false;
        TRY(core_layout_driver_restyle_slot(self, c->id, &restyled, error));
        if (restyled) {
            dirty = true;
            if (reported) {
                for (size_t edge = 0; edge < 5; edge++) {
                    bool read = (self->inset_changes.reads & (1u << edge)) != 0;
                    if (read && before.at[edge] != after.at[edge])
                        PUSH(&self->inset_changes.changes,
                             ((struct slot_id_size_i32_i32_tuple){c->id, edge, before.at[edge],
                                                                  after.at[edge]}));
                }
            }
        }
    }
    *out = dirty;
    return true;
}

// observations.rs:713-719
int32_t expansion_shift(struct expansion self) {
    return (self.policy & 32) != 0 ? self.by.at[2] : 0;
}

// observations.rs:722-741
struct expansion_option core_layout_driver_observe_expansion(struct core_layout_driver *self,
                                                             struct slot_id id, uint16_t policy) {
    const struct expansion *old =
        self->observations ? slot_id_expansion_map_get(self->observations->expansions, id) : nullptr;
    if ((old ? old->policy : 0) == policy)
        return old ? (struct expansion_option){true, *old} : (struct expansion_option){};
    if (!self->observations)
        self->observations = NEW(struct observations);
    OWN(&self->observations, observations_clone(self->observations));
    struct observations *state = self->observations;
    if (policy == 0) {
        slot_id_expansion_map_remove(&state->expansions, id, nullptr);
        return (struct expansion_option){};
    }
    struct expansion entry = {.policy = policy};
    slot_id_expansion_map_put(&state->expansions, id, entry);
    return (struct expansion_option){true, entry};
}

// observations.rs:745-821
static bool core_layout_driver_expansion_at(struct core_layout_driver *self, const struct observations *state,
                                            struct slot_id id, struct expansion old,
                                            struct owner_block_i64_i64_triple_option alloc,
                                            struct expansion *out, struct core_fault *error) {
    // Measure from the margin edge, which stays in flow even as the border
    // reaches into the band. Use the nearest reservation, including a box inside a scroll view.
    struct expansion result = {.policy = old.policy};
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta || !meta->participates || slot_id_owner_block_map_has(state->owners, id)) {
        *out = result;
        return true;
    }
    if (!alloc.some || alloc.value.first.reserved == 0 || !meta->key.some) {
        *out = result;
        return true;
    }
    const struct owner_block *owner = &alloc.value.first;
    struct node_key key = meta->key.value;
    int64_t x = alloc.value.second;
    int64_t y = alloc.value.third - expansion_shift(old);
    struct layout_job *job = observations_job(self);
    struct simple_tree *tree = layout_job_tree(job);
    struct fragment_id_option accepted = layout_job_accepted_fragment(job, key);
    struct layout_unit_option basis = {};
    if (accepted.some) {
        const struct fragment_arena *arena = layout_job_arena(job);
        const struct fragment *fragment = fragment_arena_get(arena, accepted.value);
        basis = fragment_arena_space(arena, fragment->key.first).percent_basis.at[0];
    }
    const struct style_box_style *style = simple_tree_style(tree, key);
    struct layout_unit_option_x4 bases = {.at = {basis, basis, basis, basis}};
    struct layout_unit_option_x4 margins = {};
    enum unit_diagnostic diagnostic = {};
    if (!resolve_lengths_4(style->margin, bases, simple_tree_calc_table(tree), &margins, &diagnostic)) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct i64_x4 gaps =
        owner_block_gaps(owner, x, y, layout_unit_raw(meta->size.width), layout_unit_raw(meta->size.height));
    int64_t across[2] = {owner->size.width, owner->size.height};
    // Each side's gap, less its margin and outset, is what the box may reserve there.
    for (size_t i = 0; i < 4; i++) {
        int64_t span = across[i % 2];
        if (gaps.at[(i + 1) % 4] >= span || gaps.at[(i + 3) % 4] >= span)
            continue;
        int32_t by = style->flex_outset ? layout_unit_raw(style->flex_outset->by.at[i]) : 0;
        int64_t margin = margins.at[i].some ? layout_unit_raw(margins.at[i].value) : 0;
        int64_t gap = gaps.at[i] + by - margin;
        if (gap <= 0 || gap > owner_block_reserved_depth(owner, i, 0) || ((old.policy & 32) != 0 && i != 2))
            continue;
        result.by.at[i] = not_below_zero((int32_t)gap - owner_block_reserved_depth(owner, i, old.policy));
    }
    if (!edges_all_zero(result.by) && (old.policy & 32) == 0) {
        result.basis = basis;
        if (meta->parent.some) {
            struct node_key_option parent_key = core_layout_driver_key_of(self, meta->parent.value);
            if (parent_key.some) {
                const struct style_box_style *parent = simple_tree_style(tree, parent_key.value);
                if (parent->display == STYLE_DISPLAY_FLEX) {
                    size_t main = parent->flex_direction == STYLE_FLEX_DIRECTION_COLUMN
                                  || parent->flex_direction == STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
                    result.main = (struct size_option){true, main};
                    result.stretch = style_box_style_cross_alignment(style, parent, 1 - main).second;
                }
            }
        }
    }
    *out = result;
    return true;
}

// observations.rs:823-921
bool core_layout_driver_expand_box(struct core_layout_driver *self, struct style_box_style *style,
                                   const struct computed_style *authored, struct expansion expansion,
                                   struct core_fault *error) {
    struct i32_x4 by = expansion.by;
    if (edges_all_zero(by) || (expansion.policy & 32) != 0)
        return true;
    if (expansion.main.some && style->position != STYLE_POSITION_ABSOLUTE) {
        struct layout_unit_x4 outset_by = {};
        for (size_t i = 0; i < 4; i++)
            outset_by.at[i] = layout_unit_from_raw(by.at[i]);
        style->flex_outset = BOX((struct flex_outset){.by = outset_by, .fixed = LAYOUT_UNIT_ZERO});
    } else {
        for (size_t i = 0; i < 4; i++) {
            struct layout_unit delta = layout_unit_from_raw(-by.at[i]);
            struct length_value margin = style->margin.at[i];
            style->margin.at[i] =
                layout_job_add_length(observations_job(self), margin, delta, LAYOUT_UNIT_MIN);
        }
    }
    for (size_t axis = 0; axis < 2; axis++) {
        const size_t *indices = AXIS_EDGES[axis];
        struct length_value size = style->size.at[axis];
        int32_t full = by.at[indices[0]] + by.at[indices[1]];
        if (full == 0)
            continue;
        bool border = style->box_sizing == STYLE_BOX_SIZING_BORDER_BOX;
        bool main =
            expansion.main.some && expansion.main.value == axis && style->position != STYLE_POSITION_ABSOLUTE;
        bool based = main && !length_value_is_auto_or_intrinsic(style->flex_basis);
        int32_t fixed = full;
        int32_t uncovered = 0;
        for (size_t k = 0; k < 2; k++) {
            size_t i = indices[k];
            int32_t credit = 0;
            TRY(expand_box_px(style->padding.at[i], expansion.basis, observations_calc(self), &credit,
                              error));
            // Only padding gained from this extension has already
            // reduced the original border-box shrink weight.
            if (main && border && credit > 0 && by.at[i] > 0) {
                struct u32_f64_pair_option input = value_style_value_math_input(authored->padding.at[i]);
                if (input.some) {
                    struct length_value_i32_option_pair resolved = {};
                    struct length_value initial = {.kind = LENGTH_VALUE_PX, .px = 0.0f};
                    TRY(core_layout_driver_resolve_before_extension(
                        self, input.value, false, initial, (struct size_option){}, by, &resolved, error));
                    int32_t previous = 0;
                    TRY(expand_box_px(resolved.first, expansion.basis, observations_calc(self), &previous,
                                      error));
                    fixed -= (int32_t)clamp_between(credit - previous, 0, by.at[i]);
                }
            }
            uncovered += (expansion.whole & (1u << i)) != 0 ? by.at[i] : not_below_zero(by.at[i] - credit);
        }
        // Definite border-box constraints include padding even when the
        // preferred size is automatic. Only content lengths get credit.
        struct layout_unit extra = layout_unit_from_raw(border ? full : uncovered);
        struct length_value *lengths[3] = {&style->size.at[axis], &style->min_size.at[axis],
                                           &style->max_size.at[axis]};
        for (size_t n = 0; n < 3; n++) {
            struct length_value *length = lengths[n];
            if (!length_value_is_auto_or_intrinsic(*length))
                *length = layout_job_add_length(observations_job(self), *length, extra, LAYOUT_UNIT_ZERO);
        }
        if (main && (based || !length_value_is_auto_or_intrinsic(size))) {
            if (style->flex_outset)
                style->flex_outset->fixed = layout_unit_from_raw(border ? fixed : uncovered);
            if (based && border) {
                struct length_value basis = style->flex_basis;
                style->flex_basis =
                    layout_job_add_length(observations_job(self), basis, extra, LAYOUT_UNIT_ZERO);
            }
        } else if (length_value_is_auto_or_intrinsic(size) && uncovered > 0) {
            // Stretch already fills the released space. In an intrinsic
            // direction reserve the unused part after the content.
            struct layout_unit reserved = layout_unit_from_raw(uncovered);
            size_t end = indices[1];
            bool intrinsic = false;
            if (style->position == STYLE_POSITION_ABSOLUTE) {
                for (size_t k = 0; k < 2 && !intrinsic; k++)
                    intrinsic = style->inset.at[indices[k]].kind == LENGTH_VALUE_AUTO;
            } else {
                intrinsic = expansion.main.some ? (main || !expansion.stretch) : axis == 1;
            }
            if (intrinsic) {
                struct length_value padding = style->padding.at[end];
                style->padding.at[end] =
                    layout_job_add_length(observations_job(self), padding, reserved, LAYOUT_UNIT_ZERO);
            }
        }
    }
    return true;
}

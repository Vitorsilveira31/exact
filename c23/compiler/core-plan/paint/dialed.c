// engine/core-plan/src/paint/dialed.rs
#include "../core-plan.h"

// The dial test of `filled_hold`: every dial counts as changed.
static bool dial_always_changed(void *context, uint8_t dial) {
    (void)context;
    (void)dial;
    return true;
}

// dialed.rs:17-21
void filled_hold(struct filled *self, uint32_t index, struct core_plan_paint_op *op) {
    if (core_plan_paint_op_fill(op, self->values, dial_always_changed, nullptr))
        PUSH(&self->held, index);
}

// The dials of a refill: the values the operations were filled at, and the new ones.
struct refill_dials {
    struct u64_list old, values;
};

static bool refill_dial_changed(void *context, uint8_t dial) {
    const struct refill_dials *dials = context;
    bool was = dial < dials->old.count, is = dial < dials->values.count;
    if (was != is)
        return true;
    return was && dials->old.at[dial] != dials->values.at[dial];
}

// dialed.rs:26-43
// Compute the colours that follow a changed dial. False for an operation without any.
bool core_plan_paint_op_fill(struct core_plan_paint_op *self, struct u64_list values,
                             bool (*changed)(void *context, uint8_t), void *context) {
    if (self->kind != CORE_PLAN_PAINT_OP_MODED || !self->moded.dialed)
        return false;
    struct moded *moded = self->moded.dialed;
    EACH (dial, moded->dials) {
        if (!dials_dialed_follows(dial, changed, context))
            continue;
        uint32_t at = dial->value;
        // A filled declaration has the shape of the one that it came from.
        struct core_plan_paint_op_option op =
            core_plan_paint_op_from(dials_dialed_fill(dial, &moded->values.at[at], values));
        if (op.some)
            self->moded.ops.at[at] = op.value;
    }
    return true;
}

// dialed.rs:45-57
bool core_plan_paint_op_follows(const struct core_plan_paint_op *self, uint8_t mode,
                                bool (*changed)(void *context, uint8_t), void *context) {
    if (self->kind != CORE_PLAN_PAINT_OP_MODED || !self->moded.dialed)
        return false;
    const struct u8_list *by = &self->moded.by;
    bool has_mode = mode < by->count;
    EACH (dial, self->moded.dialed->dials) {
        if (has_mode && dial->value == by->at[mode] && dials_dialed_follows(dial, changed, context))
            return true;
    }
    return false;
}

// dialed.rs:61-64
struct core_plan_paint_op *op_slab_get_mut(struct op_slab *self, uint32_t index) {
    struct size_size_pair loc = op_slab_loc(index);
    if (!self->chunks.some)
        return nullptr;
    struct core_plan_paint_op_option_list_option *chunk = &self->chunks.value->at[loc.first];
    if (!chunk->some)
        return nullptr;
    struct core_plan_paint_op_option *slot = &chunk->value.at[loc.second];
    return slot->some ? &slot->value : nullptr;
}

// dialed.rs:66-81
void op_slab_refill(struct op_slab *self, struct u64_list values) {
    if (u64_list_equal(self->dials.values, values))
        return;
    struct filled taken = TAKE(&self->dials);
    struct refill_dials changed = {taken.values, values};
    EACH (index, taken.held) {
        struct core_plan_paint_op *op = op_slab_get_mut(self, *index);
        if (op)
            core_plan_paint_op_fill(op, values, refill_dial_changed, &changed);
    }
    self->dials = (struct filled){COPY(values), taken.held};
}

// dialed.rs:86-93
void paint_rows_refill(struct paint_rows *self, struct u64_list values) {
    op_slab_refill(&self->ops, values);
    op_slab_refill(&self->dynamic_ops, values);
#if !EXACT_CORE_PRODUCT
    if (self->filters.some)
        op_slab_refill(&self->filters.value->ops, values);
#endif
}

// dialed.rs:97-132
// Whether the paint of a mounted declaration, with these choices in this mode, reads a changed dial.
bool paint_rows_follows(struct paint_rows *self, const struct plan *p, uint32_t declaration,
                        const struct properties_properties *properties, uint8_t mode,
                        bool (*changed)(void *context, uint8_t), void *context) {
    uint64_t tag = paint_rows_ensure(self, p, declaration);
    struct paint_source_list_option sources = paint_cache_slice(&self->cache, tag);
    if (!sources.some)
        return false;
    EACH (source, sources.value) {
        const struct core_plan_paint_op *op = nullptr;
        switch (source->kind) {
        case PAINT_SOURCE_FIXED:
            op = op_slab_get(&self->ops, source->fixed);
            break;
        case PAINT_SOURCE_CHOICE: {
            struct choice_choices *choices = &self->cache.choices.at[source->choice.second];
            struct u32_option choice = properties_properties_style_choice(properties, source->choice.first);
            // The `nth` of a clone of the range: the choice counts from its start.
            if (choice.some && (uint64_t)choices->ops.start + choice.value < choices->ops.end)
                op = op_slab_get(&self->ops, choices->ops.start + choice.value);
            break;
        }
        case PAINT_SOURCE_DYNAMIC: {
            if (source->dynamic == GENERATED_STYLE_ID_ROTATE)
                break;
            struct u32_option choice = properties_properties_style_choice(properties, source->dynamic);
            if (!choice.some)
                break;
#if !EXACT_CORE_PRODUCT
            if (source->dynamic == GENERATED_STYLE_ID_FILTER) {
                if (self->filters.some)
                    op = op_slab_get(&self->filters.value->ops, choice.value);
            } else {
                op = op_slab_get(&self->dynamic_ops, choice.value);
            }
#else
            op = op_slab_get(&self->dynamic_ops, choice.value);
#endif
            break;
        }
        case PAINT_SOURCE_INLINE:
            break;
        }
        if (op && core_plan_paint_op_follows(op, mode, changed, context))
            return true;
    }
    return false;
}

// The dials found so far by `dialed_may_follow`.
struct may_follow {
    struct slice_u8_pair_list names;
    uint8_t dials;
};

static void may_follow_word(void *context, struct slice text) {
    struct may_follow *m = context;
    EACH (name, m->names) {
        if (slice_contains(text, name->first))
            m->dials |= name->second;
    }
}

static void may_follow_all(struct may_follow *m) {
    EACH (name, m->names)
        m->dials |= name->second;
}

static bool style_has_colour(struct bindings_row b) {
    struct generated_style_id_option id = bindings_row_style_id(b);
    if (!id.some)
        return false;
    struct paint_field_option field = paint_field_field(generated_style_id_name(id.value));
    return field.some && dials_has_colour(field.value);
}

static void may_follow_binding(const struct plan *p, uint32_t id, struct may_follow *m) {
    struct bindings_row b = plan_binding(p, id);
    bool colour = (b.kind == BINDING_KIND_STYLE && style_has_colour(b))
                  || bindings_row_is_style(b, GENERATED_STYLE_ID_PLACEHOLDER_COLOR);
    if (colour && !code_closed_string_words(p, b, may_follow_word, m))
        may_follow_all(m);
}

// dialed.rs:137-158
// The dials of the `names` that some value of the node's paint can hold. An open value can
// hold each.
uint8_t dialed_may_follow(const struct plan *p, uint32_t id, struct slice_u8_pair_list names) {
    struct may_follow m = {names, 0};
    struct nodes_row node = plan_node(p, id);
    EACH (binding, bindings_range_iter(node.bindings))
        may_follow_binding(p, *binding, &m);
    const struct looks_row *look = sites_pressed_look(p, id);
    if (look) {
        EACH (binding, bindings_range_iter(look->bindings))
            may_follow_binding(p, *binding, &m);
    }
    return m.dials;
}

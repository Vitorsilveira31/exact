// engine/core-plan/src/paint/rows.rs
#include "../core-plan.h"
#if EXACT_CANVAS_DRAW || EXACT_ENGINE_DEVELOPMENT
#include "../presentation-edit.h"
#endif

#if !EXACT_CORE_PRODUCT
static bool paint_rows_invalid_filter(struct paint_rows *self, uint32_t index);
#endif
static bool paint_rows_body_dependency(struct paint_rows *self, const struct plan *plan, uint32_t id,
                                       struct u16_bool_u32_u32_tuple_bool_option_map *cold);

struct paint_rows_link_sets {
    struct u32_set declarations;
    struct u32_set slots;
};

// The operation at `index` of `self.ops` is a root scalar.
static bool paint_rows_reads_root_scalar(struct paint_rows *self, uint32_t index) {
    const struct core_plan_paint_op *op = op_slab_get(&self->ops, index);
    return op && op->kind == CORE_PLAN_PAINT_OP_ROOT_SCALAR;
}

// A declaration's style binding may read the body.
static bool paint_rows_has_style_body(const struct plan *plan, uint32_t id) {
    EACH (b, bindings_range_iter(plan_node(plan, id).bindings)) {
        struct bindings_row row = plan_binding(plan, *b);
        if (row.kind == BINDING_KIND_STYLE && paint_may_read_body(plan, row))
            return true;
    }
    return false;
}

static bool paint_rows_link_reads(void *context, uint32_t slot, struct u32_option declaration) {
    struct paint_rows_link_sets *sets = context;
    if (declaration.some)
        return u32_set_has(sets->declarations, declaration.value);
    return u32_set_has(sets->slots, slot);
}

// A `f32` pair as its bits.
static struct u32_x2 paint_rows_bits_pair(struct f32_x2 pair) {
    return (struct u32_x2){{float_bits(pair.at[0]), float_bits(pair.at[1])}};
}

// Err(CoreFault::InvalidPlan) written to `error`.
static bool paint_rows_refuse(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
    return false;
}

static bool paint_rows_clear_inline(struct paint_field kind, uint16_t ordinal, struct core_turn *turn,
                                    struct slot_id site, struct core_fault *error) {
    if (kind.kind == PAINT_FIELD_TRANSLATE_Z)
        return core_turn_clear_style_choice(turn, site, ordinal, error);
    return core_turn_clear_style_choice_pair(turn, site, ordinal, error);
}

// The parser's declaration for a dynamic value, pushed as an operation of `dynamic_ops`.
static struct u32_option paint_rows_parse_dynamic(struct paint_rows *self, const struct plan *plan,
                                                  struct bindings_row binding,
                                                  const struct plan_value *value) {
    struct computed_declaration decl = {};
    if (value->kind == PLAN_VALUE_OPTION && !value->option) {
        if (binding.id == GENERATED_STYLE_ID_ANIMATION)
            decl =
                (struct computed_declaration){.kind = COMPUTED_DECLARATION_EMPTY_ANIM, .empty_anim = false};
        else if (binding.id == GENERATED_STYLE_ID_EXIT_ANIMATION)
            decl = (struct computed_declaration){.kind = COMPUTED_DECLARATION_EMPTY_ANIM, .empty_anim = true};
        else
            decl = (struct computed_declaration){.kind = COMPUTED_DECLARATION_CLEAR};
    } else {
        struct computed_declaration_option parsed = self->parse(plan, binding, value);
        if (!parsed.some)
            return (struct u32_option){};
        decl = parsed.value;
    }
    struct core_plan_paint_op_option op = core_plan_paint_op_from(decl);
    if (!op.some)
        return (struct u32_option){};
    return op_slab_push(&self->dynamic_ops, op.value);
}

#if !EXACT_CORE_PRODUCT
// rows.rs:53-58
static bool paint_rows_invalid_filter(struct paint_rows *self, uint32_t index) {
    if (!self->filters.some)
        return false;
    const struct core_plan_paint_op *op = op_slab_get(&self->filters.value->ops, index);
    return op && op->kind == CORE_PLAN_PAINT_OP_INVALID_FILTER;
}
#endif

// rows.rs:60-79
uint64_t paint_rows_ensure(struct paint_rows *self, const struct plan *plan, uint32_t declaration) {
    uint64_t cached = paint_cache_tag(&self->cache, declaration);
    if (cached != 0)
        return cached;
    if (declaration >= plan->nodes.count || bindings_range_is_empty(plan_node(plan, declaration).bindings))
        return 1;
    struct paint_cache *cache = &self->cache;
    uint64_t tag = self->prepare_node(self, plan, cache, declaration);
    uint32_t page = declaration / PAINT_PAGE_SIZE;
    while (cache->pages.count <= page)
        PUSH(&cache->pages, nullptr);
    if (!cache->pages.at[page])
        cache->pages.at[page] = NEW(struct u64_x256);
    cache->pages.at[page]->at[declaration % PAINT_PAGE_SIZE] = tag;
    return tag;
}

// rows.rs:81-85
void paint_rows_warm(struct paint_rows *self, const struct plan *plan, struct u32_list order) {
    EACH (id, order)
        paint_rows_ensure(self, plan, *id);
}

#if EXACT_ENGINE_DEVELOPMENT
bool paint_rows_invalid_mounted_filter(struct paint_rows *paint, const struct plan *plan,
                                      uint32_t declaration, uint32_t index) {
    if (!paint_rows_invalid_filter(paint, index))
        return false;
    paint_rows_ensure(paint, plan, declaration);
    struct u32_u16_pair key = {declaration, GENERATED_STYLE_ID_FILTER};
    return u32_u16_pair_bindings_row_map_has(paint->cache.dynamic_bindings, key);
}
#endif

#if EXACT_CANVAS_DRAW || EXACT_ENGINE_DEVELOPMENT
bool paint_rows_reads_body(struct paint_rows *paint, const struct plan *plan, uint32_t node) {
    struct u16_bool_u32_u32_tuple_bool_option_map cold = {};
    return paint_rows_body_dependency(paint, plan, node, &cold);
}
#endif

// rows.rs:92-111
static bool paint_rows_body_dependency(struct paint_rows *self, const struct plan *plan, uint32_t id,
                                       struct u16_bool_u32_u32_tuple_bool_option_map *cold) {
    if (!self->has_corner || id >= plan->nodes.count)
        return false;
    uint64_t tag = paint_cache_tag(&self->cache, id);
    if (tag != 0) {
        struct paint_source_list_option sources = paint_cache_slice(&self->cache, tag);
        if (!sources.some)
            return false;
        EACH (source, sources.value) {
            if (source->kind == PAINT_SOURCE_FIXED && paint_rows_reads_root_scalar(self, source->fixed))
                return true;
            if (source->kind == PAINT_SOURCE_CHOICE) {
                const struct choice_choices *choice = &self->cache.choices.at[source->choice.second];
                for (uint32_t i = choice->ops.start; i < choice->ops.end; i++)
                    if (paint_rows_reads_root_scalar(self, i))
                        return true;
            }
            if (source->kind == PAINT_SOURCE_DYNAMIC && paint_corner_index(source->dynamic).some)
                return true;
        }
        return false;
    }
    return self->reads_body_cold(self, plan, id, cold);
}

// rows.rs:113-143
void paint_rows_link_body_paint(struct paint_rows *self, const struct plan *plan, struct core_session *core,
                                struct u32_list order) {
    // Repeated declarations share their operands. Keep just the dependency
    // decision for this scan, so dormant nodes need no permanent paint rows.
    struct u16_bool_u32_u32_tuple_bool_option_map cold = {};
    struct paint_rows_link_sets sets = {};
    for (uint32_t id = 0; id < plan->nodes.count; id++)
        if (paint_rows_has_style_body(plan, id) && paint_rows_body_dependency(self, plan, id, &cold))
            u32_set_add(&sets.declarations, id);
    if (!sets.declarations.count) {
        core_session_clear_body_paint(core);
        return;
    }
    for (uint32_t i = 0; i < order.count; i++)
        if (u32_set_has(sets.declarations, order.at[i]))
            u32_set_add(&sets.slots, i);
    core_session_link_body_paint(core, paint_rows_link_reads, BOX(sets));
}

// rows.rs:145-147
bool paint_rows_has_regional(struct paint_rows *self) {
    return self->mounted || self->dynamic;
}

// rows.rs:149-173
struct u32_option paint_rows_regional_choice(struct paint_rows *self, const struct plan *plan,
                                             uint32_t declaration, uint16_t ordinal,
                                             struct literal_literal value) {
    uint64_t tag = paint_rows_ensure(self, plan, declaration);
    const struct choice_choices *choice = paint_cache_choice_for(&self->cache, tag, ordinal);
    if (choice) {
        if (value.kind == LITERAL_LITERAL_NUMBER)
            return choice_keys_number(&self->cache.keys, choice, value.number);
        if (value.kind == LITERAL_LITERAL_STR)
            return choice_keys_string(&self->cache.keys, choice, value.str);
        return (struct u32_option){};
    }
    struct bindings_row *binding = u32_u16_pair_bindings_row_map_get(
        self->cache.dynamic_bindings, (struct u32_u16_pair){declaration, ordinal});
    if (!binding)
        return (struct u32_option){};
    struct bindings_row found = *binding;
    struct plan_value val = {};
    if (value.kind == LITERAL_LITERAL_NUMBER)
        val = (struct plan_value){PLAN_VALUE_NUMBER, .number = value.number};
    else if (value.kind == LITERAL_LITERAL_STR)
        val = plan_value_str(value.str);
    else
        val = (struct plan_value){PLAN_VALUE_BOOL, .bool_ = value.bool_};
    return paint_rows_intern_binding(self, plan, found, &val);
}

// rows.rs:175-243
struct u32_option paint_rows_intern_binding(struct paint_rows *self, const struct plan *plan,
                                            struct bindings_row binding, const struct plan_value *value) {
    if (!self->dynamic)
        return (struct u32_option){};
    uint16_t id = binding.id;
    bool written = binding.written;
    // A drag can produce a new angle every frame. Keep its bits on the row
    // so neither the intern table nor a design reload owns the sample.
    if (id == GENERATED_STYLE_ID_ROTATE) {
        if (value->kind != PLAN_VALUE_NUMBER)
            return (struct u32_option){};
        struct f32_option deg = paint_degrees(value->number);
        if (!deg.some)
            return (struct u32_option){};
        return (struct u32_option){true, float_bits(deg.value)};
    }
#if !EXACT_CORE_PRODUCT
    if (id == GENERATED_STYLE_ID_FILTER) {
        if (value->kind == PLAN_VALUE_OPTION && !value->option)
            return (struct u32_option){true, UINT32_MAX};
        struct slice_option text = plan_value_as_str(value);
        if (!text.some)
            return (struct u32_option){};
        if (!self->filters.some)
            self->filters = (struct preview_filters_box_option){true, BOX((struct preview_filters){})};
        struct preview_filters *filters = self->filters.value;
        uint32_t *known = slice_u32_map_get(filters->choices, text.value);
        if (known) {
            if (paint_rows_invalid_filter(self, *known))
                return (struct u32_option){};
            return (struct u32_option){true, *known};
        }
        struct computed_declaration_option parsed = self->parse(plan, binding, value);
        if (!parsed.some)
            return (struct u32_option){};
        struct core_plan_paint_op_option op = core_plan_paint_op_from(parsed.value);
        if (!op.some)
            return (struct u32_option){};
        struct u32_option index = op_slab_push(&filters->ops, op.value);
        if (!index.some)
            return (struct u32_option){};
        slice_u32_map_put(&filters->choices, text.value, index.value);
        return index;
    }
#endif
    struct u64_option scalar = {};
    if (value->kind == PLAN_VALUE_NUMBER) {
        scalar = (struct u64_option){true, double_bits(value->number)};
    } else if (!(value->kind == PLAN_VALUE_OPTION && !value->option)) {
        struct slice_option text = plan_value_as_str(value);
        if (!text.some)
            return (struct u32_option){};
        struct slice_u32_map *strings = u16_bool_pair_slice_u32_map_map_entry(
            &self->cache.dynamic_strings, (struct u16_bool_pair){id, written}, nullptr);
        uint32_t *known = slice_u32_map_get(*strings, text.value);
        if (known)
            return (struct u32_option){true, *known};
        struct u32_option idx = paint_rows_parse_dynamic(self, plan, binding, value);
        if (!idx.some)
            return (struct u32_option){};
        slice_u32_map_put(strings, text.value, idx.value);
        return idx;
    }
    struct u16_bool_u64_option_triple key = {id, written, scalar};
    uint32_t *known = u16_bool_u64_option_triple_u32_map_get(self->cache.dynamic_scalars, key);
    if (known)
        return (struct u32_option){true, *known};
    struct u32_option idx = paint_rows_parse_dynamic(self, plan, binding, value);
    if (!idx.some)
        return (struct u32_option){};
    u16_bool_u64_option_triple_u32_map_put(&self->cache.dynamic_scalars, key, idx.value);
    return idx;
}

// rows.rs:245-265
bool paint_rows_publish_host_style(struct paint_rows *self, const struct plan *plan, uint32_t declaration,
                                   uint16_t field, const struct plan_value *value, struct core_turn *turn,
                                   struct slot_id site, struct core_fault *error) {
    struct paint_field_option kind = paint_inline_kind(field);
    if (kind.some) {
        paint_rows_ensure(self, plan, declaration);
        struct bindings_row *binding = u32_u16_pair_bindings_row_map_get(
            self->cache.dynamic_bindings, (struct u32_u16_pair){declaration, field});
        if (binding)
            return paint_rows_publish_inline(self, plan, *binding, field, kind.value, value, turn, site,
                                             (struct slice_list_mut_u32_pair_option){}, error);
    }
    struct u32_option idx = paint_rows_choice_index(self, plan, declaration, field, value);
    if (!idx.some)
        return paint_rows_refuse(error);
    return core_turn_set_style_choice(turn, site, field, idx.value, error);
}

// rows.rs:267-357
bool paint_rows_publish_inline(struct paint_rows *self, const struct plan *plan, struct bindings_row binding,
                               uint16_t ordinal, struct paint_field kind, const struct plan_value *value,
                               struct core_turn *turn, struct slot_id site,
                               struct slice_list_mut_u32_pair_option journal, struct core_fault *error) {
    if (value->kind == PLAN_VALUE_OPTION && !value->option)
        return paint_rows_clear_inline(kind, ordinal, turn, site, error);
    // A refreshed list gives each field its part of a `translate` in numbers.
    if (REFRESHES) {
        if (kind.kind == PAINT_FIELD_TRANSLATE && value->kind == PLAN_VALUE_RECORD) {
            const struct plan_value *offset = value->record.at;
            if (value->record.count != 2 || offset[0].kind != PLAN_VALUE_NUMBER
                || offset[1].kind != PLAN_VALUE_NUMBER)
                return paint_rows_refuse(error);
            struct u32_x2 pair = {{float_bits((float)offset[0].number), float_bits((float)offset[1].number)}};
            return core_turn_set_style_choice_pair(turn, site, ordinal, pair, error);
        }
        if (kind.kind == PAINT_FIELD_TRANSLATE_PERCENT && value->kind == PLAN_VALUE_NUMBER) {
            struct u32_x2 pair = {{float_bits((float)value->number), float_bits((float)value->number)}};
            return core_turn_set_style_choice_pair(turn, site, ordinal, pair, error);
        }
        if (kind.kind == PAINT_FIELD_TRANSLATE_Z && value->kind == PLAN_VALUE_NUMBER)
            return core_turn_set_style_choice(turn, site, ordinal, float_bits((float)value->number), error);
    }
    struct slice_option text = plan_value_as_str(value);
    if (text.some) {
        if (slice_equal_ignore_case(slice_trim_of(text.value, TEXT("\t\n\f\r ")), TEXT("none")))
            return paint_rows_clear_inline(kind, ordinal, turn, site, error);
        if (kind.kind == PAINT_FIELD_SCALE) {
            struct f32_x2_option pair = scale_parse(text.value);
            if (pair.some)
                return core_turn_set_style_choice_pair(turn, site, ordinal, paint_rows_bits_pair(pair.value),
                                                       error);
        } else {
            struct f32_x2_f32_x2_f32_triple_option parts = computed_parse_translate_parts_open(text.value);
            if (parts.some) {
                if (kind.kind == PAINT_FIELD_TRANSLATE_Z)
                    return core_turn_set_style_choice(turn, site, ordinal, float_bits(parts.value.third),
                                                      error);
                struct f32_x2 pair =
                    kind.kind == PAINT_FIELD_TRANSLATE ? parts.value.first : parts.value.second;
                return core_turn_set_style_choice_pair(turn, site, ordinal, paint_rows_bits_pair(pair),
                                                       error);
            }
        }
    }
    if (!self->dynamic)
        return paint_rows_refuse(error);
    struct computed_declaration_option decl = self->parse(plan, binding, value);
    if (!decl.some) {
        if (!plan_value_as_str(value).some)
            return paint_rows_refuse(error);
        const char *name;
        if (kind.kind == PAINT_FIELD_TRANSLATE)
            name = "translate";
        else if (kind.kind == PAINT_FIELD_SCALE)
            name = "scale";
        else
            return paint_rows_clear_inline(kind, ordinal, turn, site, error);
        if (journal.some)
            PUSH(journal.value.first, format("view {}: invalid {} value; unset", journal.value.second, name));
        return paint_rows_clear_inline(kind, ordinal, turn, site, error);
    }
    struct computed_declaration d = decl.value;
    if (d.kind == COMPUTED_DECLARATION_CLEAR)
        return paint_rows_clear_inline(kind, ordinal, turn, site, error);
    if (d.kind == COMPUTED_DECLARATION_PAINT && paint_field_equal(d.paint.field, kind)) {
        if (d.paint.value.kind == PAINT_VALUE_PAIR && kind.kind != PAINT_FIELD_TRANSLATE_Z)
            return core_turn_set_style_choice_pair(turn, site, ordinal, d.paint.value.pair, error);
        if (d.paint.value.kind == PAINT_VALUE_POINTS && kind.kind == PAINT_FIELD_TRANSLATE_Z)
            return core_turn_set_style_choice(turn, site, ordinal, d.paint.value.points, error);
    }
    return paint_rows_refuse(error);
}

// rows.rs:359-374
struct u32_option paint_rows_choice_index(struct paint_rows *self, const struct plan *plan,
                                          uint32_t declaration, uint16_t field,
                                          const struct plan_value *value) {
    uint64_t tag = paint_rows_ensure(self, plan, declaration);
    const struct choice_choices *choice = paint_cache_choice_for(&self->cache, tag, field);
    if (choice)
        return choice_keys_index(&self->cache.keys, choice, value);
    struct bindings_row *binding = u32_u16_pair_bindings_row_map_get(
        self->cache.dynamic_bindings, (struct u32_u16_pair){declaration, field});
    if (!binding)
        return (struct u32_option){};
    return paint_rows_intern_binding(self, plan, *binding, value);
}

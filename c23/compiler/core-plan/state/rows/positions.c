// engine/core-plan/src/state/rows/positions.rs
#include "../../core-plan.h"

#if EXACT_POSITIONS
// positions.rs:15-18
struct f32_x2_option positions_pixels(const struct plan_value *value) {
    struct slice_option text = plan_value_as_str(value);
    if (!text.some)
        return (struct f32_x2_option){};
    struct f32_x2_f32_x2_f32_triple_option parts = computed_parse_translate_parts_open(text.value);
    if (!parts.some)
        return (struct f32_x2_option){};
    struct f32_x2 percent = parts.value.second;
    if (percent.at[0] != 0.0f || percent.at[1] != 0.0f || parts.value.third != 0.0f)
        return (struct f32_x2_option){};
    return (struct f32_x2_option){true, parts.value.first};
}
#endif

#if EXACT_POSITIONS
// positions.rs:21-23
void state_session_settle_positions(struct state_session *self) {
    core_session_settle_positions(&self->core);
}
#endif

#if EXACT_POSITIONS
// The `translation` closure of positions.rs:43.
static bool positions_translation(const struct leaf_binding *b) {
    return b->field.kind == PROPERTIES_FIELD_HOST_STYLE && paint_translate_kind(b->field.host_style).some;
}

// positions.rs:44: `plan.bindings.iter().all(translation)`.
static bool positions_all_translation(struct leaf_binding_list bindings) {
    EACH (b, bindings)
        if (!positions_translation(b))
            return false;
    return true;
}

// positions.rs:25-85
bool state_session_mount_positions(struct state_session *self, const struct snapshot_snapshot *scene) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state || !state->region.some)
        return false;
    struct mounted_region *region = &state->region.value;
    if (!region->rows.some || region->rows.value.second.kind != ANY_CORE_PLAN_ROWS_ROWS)
        return false;
    const struct core_plan_rows_rows *rows = region->rows.value.second.at;
    if (rows->column || !rows->width.some || rows->width.value != 1 || rows->duplicates
        || mounted_region_windows(region))
        return false;
    const struct rows_kept *kept0 = FIRST(rows->kept);
    if (!kept0)
        return false;
    const struct slot_id *slot0 = FIRST(kept0->slots);
    if (!slot0)
        return false;
    uint32_t first = slot0->slot;
    struct u32_option decl = core_session_declaration(&self->core, slot_id_initial(first));
    if (!decl.some)
        return false;
    struct forest *forest = nullptr;
    struct trap error = {};
    if (!links_forest(mounted_region_program(region), &forest, &error))
        return false;
    struct leaf_binding_plan_option prepared =
        forest_prepare_leaf_plan(forest, rows->region, decl.value, self->plan);
    if (!prepared.some)
        return false;
    struct leaf_binding_plan plan = prepared.value;
    struct properties_field wanted = {.kind = PROPERTIES_FIELD_HOST_STYLE,
                                      .host_style = GENERATED_STYLE_ID_TRANSLATE};
    struct leaf_binding *binding = nullptr;
    EACH (b, plan.bindings) {
        if (properties_field_equal(b->field, wanted)) {
            binding = b;
            break;
        }
    }
    if (!binding)
        return false;
    if (plan.primary_count != 1 || !positions_all_translation(plan.bindings))
        return false;
    struct f32_x2_list base = {};
    struct size_list charges = {};
    for (uint32_t i = 0; i < rows->kept.count; i++) {
        const struct rows_kept *k = &rows->kept.at[i];
        struct slot_id slot = slot_id_initial(first + i);
        uint32_t node = slot.slot + 1;
        if (k->slots.count != 1 || !slot_id_equal(k->slots.at[0], slot))
            return false;
        if (k->nested.count)
            return false;
        struct u32_option here = core_session_declaration(&self->core, slot);
        if (!here.some || here.value != decl.value)
            return false;
        struct properties_field_plan_value_option_pair_list fields =
            instances_instances_plan_value_fields(&region->live, slot);
        if (binding->field_index >= fields.count)
            return false;
        const struct properties_field_plan_value_option_pair *pair = &fields.at[binding->field_index];
        if (fields.count != plan.stored_len || !properties_field_equal(pair->first, binding->field))
            return false;
        if (!pair->second.some)
            return false;
        const struct plan_value *value = &pair->second.value;
        struct f32_x2_option offset = positions_pixels(value);
        if (!offset.some)
            return false;
        if (!snapshot_snapshot_plain_leaf(scene, node, HOST_UIKIT, offset.value))
            return false;
        PUSH(&base, offset.value);
        if (k->bytes < k->key_bytes)
            return false;
        size_t rest = k->bytes - k->key_bytes;
        size_t text = plan_value_text_len(value);
        if (rest < text)
            return false;
        PUSH(&charges, rest - text);
    }
    if (!region->rows.some || region->rows.value.second.kind != ANY_CORE_PLAN_ROWS_ROWS)
        return false;
    struct core_plan_rows_rows *mut_rows = region->rows.value.second.at;
    struct column column = {plan, {first, BOX(base)}, charges};
    mut_rows->column = BOX(column);
    return true;
}
#endif

#if EXACT_POSITIONS
// The `reading_with` closure of positions.rs:114: one occurrence's leaf plan.
struct column_refresh_step {
    struct forest *forest;
    const struct column *column;
    const struct core_plan_rows_rows *rows;
    const struct plan *p;
    struct core_eval_scratch *scratch;
    struct plan_value_list *values;
    const struct rows_kept *kept;
    size_t index;
};

static bool column_refresh_run(void *context, struct core_eval_scope *scope, struct size_option *out,
                               struct trap *error) {
    const struct column_refresh_step *step = context;
    return forest_run_leaf_plan(step->forest, step->rows->region, &step->column->plan, &step->rows->context,
                                step->p, scope, step->scratch, &step->kept->item, step->index,
                                step->column->charges.at[step->index], step->values, out, error);
}

// positions.rs:100-138
struct f32_x2_list_option column_refresh(const struct column *self, const struct core_plan_rows_rows *rows,
                                         const struct rows_program *program, const struct plan *p,
                                         struct core_eval_scope *scope) {
    struct forest *forest = nullptr;
    struct trap error = {};
    if (!links_forest(program->program, &forest, &error))
        return (struct f32_x2_list_option){};
    struct f32_x2_list next = {};
    struct core_eval_scratch scratch = {};
    struct plan_value_list values = {};
    struct size_set empty = {};
    size_t bytes = 0;
    for (uint32_t i = 0; i < rows->kept.count; i++) {
        const struct rows_kept *kept = &rows->kept.at[i];
        struct column_refresh_step step = {forest, self, rows, p, &scratch, &values, kept, i};
        struct size_option_size_set_pair run = {};
        if (!rows_reading_with_size_option(scope, empty, column_refresh_run, &step, &run, &error))
            return (struct f32_x2_list_option){};
        if (!size_set_equal(run.second, *kept->reads))
            return (struct f32_x2_list_option){};
        empty = (struct size_set){};
        if (!run.first.some)
            return (struct f32_x2_list_option){};
        if (bytes > SIZE_MAX - run.first.value)
            return (struct f32_x2_list_option){};
        bytes += run.first.value;
        if (bytes > SIZE_MAX - kept->key_bytes)
            return (struct f32_x2_list_option){};
        bytes += kept->key_bytes;
        struct plan_value *value = POP(&values);
        if (!value)
            return (struct f32_x2_list_option){};
        struct f32_x2_option pixels = positions_pixels(value);
        if (!pixels.some)
            return (struct f32_x2_list_option){};
        PUSH(&next, pixels.value);
    }
    if (bytes <= rows->limit)
        return (struct f32_x2_list_option){true, next};
    return (struct f32_x2_list_option){};
}
#endif

// engine/core-plan/src/state/rows/leaves.rs
#include "../../core-plan.h"

// The host refresh that has nothing to write: the Rust `Ok(None)`.
static bool leaves_refuse(struct host_refresh_option *out) {
    *out = (struct host_refresh_option){};
    return true;
}

static bool leaves_overflow(struct rows_failure *error) {
    *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW});
    return false;
}

static size_t leaves_saturating_add(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

// The index of the plan of `decl` among the plans staged so far, or the count when there is none.
static size_t leaves_plan_index(const struct u32_leaf_binding_plan_pair_list *plans, uint32_t decl) {
    for (uint32_t i = 0; i < plans->count; i++)
        if (plans->at[i].first == decl)
            return i;
    return plans->count;
}

// The closure of `reading_with` that runs one occurrence's leaf plan.
struct leaves_run_context {
    struct forest *forest;
    uint32_t region;
    const struct leaf_binding_plan *plan;
    const struct instances_context_plan_value *context;
    const struct plan *p;
    struct core_eval_scratch *scratch;
    const struct plan_value *item;
    size_t index;
    size_t bytes;
    struct plan_value_list *values;
};

static bool leaves_run_closure(void *context, struct core_eval_scope *scope, struct size_option *out,
                               struct trap *error) {
    struct leaves_run_context *run = context;
    return forest_run_leaf_plan(run->forest, run->region, run->plan, run->context, run->p, scope,
                                run->scratch, run->item, run->index, run->bytes, run->values, out, error);
}

static void leaves_add_bindings_run(void *context, struct table_counters *counters) {
    counters->bindings_run += *(const uint64_t *)context;
}

// leaves.rs:275-460
bool core_plan_rows_rows_retained_host_styles(const struct core_plan_rows_rows *self, struct forest *forest,
                                              const struct plan *p, const struct core_turn *turn,
                                              struct core_eval_scope *scope,
                                              const struct instances_instances_plan_value *previous,
                                              bool all_readers_dirty, struct slice_set dirty,
                                              struct host_refresh_option *out, struct rows_failure *error) {
    bool all = all_readers_dirty || dirty.count == self->kept.count;
    struct size_list dirty_indices = {};
    if (!all) {
        EACH (id, dirty)
            PUSH(&dirty_indices, core_plan_rows_rows_position(self, *id));
        SORT(&dirty_indices, size_order);
    }
    size_t count = all ? self->kept.count : dirty_indices.count;
    struct u32_leaf_binding_plan_pair_list plans = {};
    struct staged_host_row_list rows = {};

    for (size_t pos = 0; pos < count; pos++) {
        size_t index = all ? pos : dirty_indices.at[pos];
        const struct rows_kept *kept = &self->kept.at[index];
        if (kept->slots.count != 1)
            return leaves_refuse(out);
        struct slot_id slot = kept->slots.at[0];
        if (kept->nested.count)
            return leaves_refuse(out);
        struct u32_option decl = core_turn_declaration(turn, slot);
        if (!decl.some)
            return leaves_refuse(out);
        size_t plan_index = leaves_plan_index(&plans, decl.value);
        if (plan_index == plans.count) {
            struct leaf_binding_plan_option prepared =
                forest_prepare_leaf_plan(forest, self->region, decl.value, p);
            if (!prepared.some)
                return leaves_refuse(out);
            PUSH(&plans, {decl.value, prepared.value});
            plan_index = plans.count - 1;
        }
        const struct leaf_binding_plan *plan = &plans.at[plan_index].second;
        struct properties_field_plan_value_option_pair_list prev_fields =
            instances_instances_plan_value_fields(previous, slot);
        if (prev_fields.count != plan->stored_len)
            return leaves_refuse(out);
        for (uint32_t b = 0; b < plan->bindings.count; b++)
            if (!properties_field_equal(prev_fields.at[plan->bindings.at[b].field_index].first,
                                        plan->bindings.at[b].field))
                return leaves_refuse(out);
        size_t old_dynamic = 0;
        for (uint32_t b = 0; b < plan->bindings.count; b++) {
            const struct leaf_binding *binding = &plan->bindings.at[b];
            if (binding->reuses_previous)
                continue;
            struct plan_value_option old = prev_fields.at[binding->field_index].second;
            old_dynamic = leaves_saturating_add(old_dynamic, old.some ? plan_value_text_len(&old.value) : 0);
        }
        if (kept->bytes < kept->key_bytes)
            return leaves_refuse(out);
        size_t after_key = kept->bytes - kept->key_bytes;
        if (after_key < old_dynamic)
            return leaves_refuse(out);
        PUSH(&rows, {index, plan_index, after_key - old_dynamic, false});
    }

    struct plan_value_list values = {};
    struct size_size_set_pair_list changed_reads = {};
    struct core_eval_scratch scratch = {};
    struct size_set empty = {};
    size_t gone = 0, fresh = 0;

    EACH (row, rows) {
        const struct rows_kept *kept = &self->kept.at[row->index];
        struct slot_id slot = kept->slots.at[0];
        const struct leaf_binding_plan *plan = &plans.at[row->plan_index].second;
        size_t start = values.count;
        struct leaves_run_context run = {forest,   self->region, plan,       &self->context, p,
                                         &scratch, &kept->item,  row->index, row->bytes,     &values};
        struct size_option_size_set_pair ran = {};
        struct trap trap = {};
        if (!rows_reading_with_size_option(scope, empty, leaves_run_closure, &run, &ran, &trap)) {
            *error = rows_failure_from_trap(trap);
            return false;
        }
        if (!ran.first.some)
            return leaves_refuse(out);
        size_t budget_after = ran.first.value;
        struct size_set reads = ran.second;

        size_t new_bytes = 0;
        if (__builtin_add_overflow(budget_after, kept->key_bytes, &new_bytes))
            return leaves_overflow(error);
        if (__builtin_add_overflow(gone, kept->bytes, &gone))
            return leaves_overflow(error);
        if (__builtin_add_overflow(fresh, new_bytes, &fresh))
            return leaves_overflow(error);
        row->bytes = new_bytes;

        struct properties_field_plan_value_option_pair_list prev_fields =
            instances_instances_plan_value_fields(previous, slot);
        size_t next = start;
        const struct plan_value *current = nullptr;
        bool changed = false;
        for (uint32_t b = 0; b < plan->bindings.count && !changed; b++) {
            const struct leaf_binding *binding = &plan->bindings.at[b];
            if (!binding->reuses_previous)
                current = &values.at[next++];
            struct plan_value_option old = prev_fields.at[binding->field_index].second;
            changed = !(old.some && links_held(&old.value, current));
        }
        row->fields_changed = changed;

        if (!size_set_equal(reads, *kept->reads)) {
            PUSH(&changed_reads, {row->index, reads});
            empty = (struct size_set){};
        } else if (reads.count <= 11) {
            // Emptying a single-leaf set keeps its root allocation for the next row.
            reads.count = 0;
            empty = reads;
        } else {
            empty = (struct size_set){};
        }
    }

    size_t kept_bytes = 0, total_bytes = 0;
    if (__builtin_sub_overflow(self->bytes, gone, &kept_bytes)
        || __builtin_add_overflow(kept_bytes, fresh, &total_bytes))
        return leaves_overflow(error);
    if (total_bytes > self->limit) {
        *error = rows_failure_from_trap(
            trap_at((struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}},
                    (struct read_site){.kind = READ_SITE_REGION, .region = self->region}));
        return false;
    }
    uint64_t bindings_run = values.count;
    table_work_table_work_count(core_turn_table_work(turn), leaves_add_bindings_run, &bindings_run);
    *out = (struct host_refresh_option){true, {plans, rows, values, changed_reads, total_bytes}};
    return true;
}

// leaves.rs:462-510
bool core_plan_rows_rows_publish_host_styles(const struct core_plan_rows_rows *self,
                                             struct host_refresh updates, struct core_turn *turn,
                                             const struct instances_instances_plan_value *previous,
                                             const struct rows_program *program, struct rows_patch *patch,
                                             struct rows_failure *error) {
    patch->bytes = updates.total_bytes;
    uint32_t changed = 0;
    size_t value_offset = 0;
    EACH (row, updates.rows) {
        const struct rows_kept *kept = &self->kept.at[row->index];
        const struct leaf_binding_plan *plan = &updates.plans.at[row->plan_index].second;
        struct plan_value_list row_values =
            SUBLIST(updates.values, value_offset, value_offset + plan->primary_count);
        value_offset += plan->primary_count;

        if (row->fields_changed) {
            struct slot_id slot = kept->slots.at[0];
            struct properties_field_plan_value_option_pair_list fields =
                properties_field_plan_value_option_pair_list_clone(
                    instances_instances_plan_value_fields(previous, slot));
            size_t next = 0;
            const struct plan_value *current = nullptr;
            for (uint32_t b = 0; b < plan->bindings.count; b++) {
                const struct leaf_binding *binding = &plan->bindings.at[b];
                if (!binding->reuses_previous)
                    current = &row_values.at[next++];
                fields.at[binding->field_index].second =
                    (struct plan_value_option){true, plan_value_clone(current)};
            }
            struct core_fault fault = {};
            if (!tree_publish_fields(turn, slot, fields, previous, &patch->live, links_held, program->publish,
                                     program->publish_context, &fault)) {
                *error = rows_failure_from_core_fault(fault);
                return false;
            }
        }

        if (changed < updates.changed_reads.count && updates.changed_reads.at[changed].first == row->index) {
            struct size_set reads = updates.changed_reads.at[changed].second;
            changed++;
            PUSH(&patch->kept, {kept->identity, {true, leaves_with_reads(kept, reads, row->bytes)}});
        } else if (row->bytes != kept->bytes) {
            PUSH(&patch->staged.row_bytes, {row->index, row->bytes});
        }
    }
    return true;
}

// leaves.rs:513-526
struct rows_kept leaves_with_reads(const struct rows_kept *kept, struct size_set reads, size_t bytes) {
    return (struct rows_kept){
        .identity = kept->identity,
        .key = plan_value_clone(&kept->key),
        .item = plan_value_clone(&kept->item),
        .reads = BOX(reads),
        .first_else = kept->first_else,
        .key_bytes = kept->key_bytes,
        .own = kept->own,
        .bytes = bytes,
        .slots = slot_id_list_clone(kept->slots),
    };
}

// leaves.rs:651-653
struct i16_option leaves_pixel(double n) {
    // `as i16` saturates, and NaN becomes zero; the value is kept only when it is the number itself.
    int16_t value = n != n ? 0 : n >= 32767.0 ? INT16_MAX : n <= -32768.0 ? INT16_MIN : (int16_t)n;
    return (double)value == n ? (struct i16_option){true, value} : (struct i16_option){};
}

// leaves.rs:722-733
struct u32_i16_i16_triple_option leaves_refresh_displacement(const struct leaves_refresh *self,
                                                             struct u32_i16_i16_triple arg1,
                                                             struct f64_list values) {
    // Invariant axes stay at their original solver coordinates.
    int16_t dx = 0, dy = 0;
    size_t count = self->bindings.count < values.count ? self->bindings.count : values.count;
    for (size_t i = 0; i < count; i++) {
        const struct properties_field *field = &self->bindings.at[i].second;
        bool left = field->kind == PROPERTIES_FIELD_STYLE && field->style.value
                    && style_prop_id_equal(field->style.id, STYLE_PROP_ID_LEFT);
        bool top = field->kind == PROPERTIES_FIELD_STYLE && field->style.value
                   && style_prop_id_equal(field->style.id, STYLE_PROP_ID_TOP);
        if (!left && !top)
            return (struct u32_i16_i16_triple_option){};
        struct i16_option pixel = leaves_pixel(values.at[i]);
        if (!pixel.some)
            return (struct u32_i16_i16_triple_option){};
        int32_t d = (int32_t)pixel.value - (left ? arg1.second : arg1.third);
        if (d < INT16_MIN || d > INT16_MAX)
            return (struct u32_i16_i16_triple_option){};
        if (left)
            dx = (int16_t)d;
        else
            dy = (int16_t)d;
    }
    return (struct u32_i16_i16_triple_option){true, {arg1.first, dx, dy}};
}

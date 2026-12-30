// engine/core-plan/src/state/rows/leaves.rs
#include "../../core-plan.h"

// The table counters one step adds to the turn's work.
struct leaves_counted {
    uint64_t rows_visited, bindings_run, rows_reconciled;
};

static void leaves_add_counted(void *context, struct table_counters *c) {
    const struct leaves_counted *n = context;
    c->rows_visited += n->rows_visited;
    c->bindings_run += n->bindings_run;
    c->rows_reconciled += n->rows_reconciled;
}

static void leaves_count(const struct core_turn *turn, struct leaves_counted n) {
    table_work_table_work_count(core_turn_table_work(turn), leaves_add_counted, &n);
}

// A trap that a read of the region's rows refused, with the region as its site.
static struct rows_failure leaves_region_failure(const struct core_plan_rows_rows *self, struct trap error) {
    return rows_failure_from_trap(
        trap_at(error, (struct read_site){.kind = READ_SITE_REGION, .region = self->region}));
}

struct leaves_offsets {
    const struct leaves_refresh *updates;
    const struct leaves_projection *group;
    struct u32_i16_i16_triple_list offsets;
};

static bool leaves_visit_offset(void *context, size_t i, struct f64_list values) {
    struct leaves_offsets *v = context;
    struct u32_i16_i16_triple_option offset =
        leaves_refresh_displacement(v->updates, v->group->bases.at[i], values);
    if (!offset.some)
        return false;
    PUSH(&v->offsets, offset.value);
    return true;
}

struct leaves_row_refresh {
    struct leaves_styles *plan;
    const struct plan *p;
    const struct rows_kept *kept;
    size_t index;
    struct properties_field_plan_value_option_pair_list_option fields;
    struct f64_list *values;
    struct u32_number_evaluator_pair_list numbers;
};

static bool leaves_refresh_row(void *context, struct core_eval_scope *scope, bool *out, struct trap *error) {
    struct leaves_row_refresh *r = context;
    return leaves_styles_refresh(r->plan, r->p, scope, &r->kept->item, r->index, r->fields, r->values,
                                 r->numbers, out, error);
}

// leaves.rs:19-98
bool core_plan_rows_rows_retained_styles(const struct core_plan_rows_rows *self, struct forest *forest,
                                         const struct plan *p, const struct core_turn *turn,
                                         struct core_eval_scope *scope,
                                         const struct instances_instances_plan_value *previous,
                                         struct leaves_update_option *out, struct rows_failure *error) {
    // Prepare the complete candidate before the first write. If any field
    // needs a new byte charge, all rows take the ordinary path together.
    struct leaves_styles_option found = forest_retained_styles(forest, self->region, p);
    if (!found.some) {
        *out = (struct leaves_update_option){};
        return true;
    }
    struct leaves_styles plan = found.value;
    struct leaves_refresh updates = {.bindings = leaves_styles_bindings(&plan)};
    const struct leaves_projection *projection = self->projection;
    struct u32_number_evaluator_pair_list numbers =
        projection ? projection->numbers : (struct u32_number_evaluator_pair_list){};
    // Complete projections read one fixed slot. Only the displacements
    // survive each row. A failed conversion discards the entire group.
    if (projection && leaves_styles_prepared(&plan, numbers)) {
        struct leaves_offsets visit = {&updates, projection, {}};
        struct plan_value_ref_list items = {};
        EACH (k, self->kept)
            PUSH(&items, &k->item);
        struct size_option stopped;
        struct trap trap;
        if (!leaves_styles_refresh_numbers(&plan, p, scope, items, numbers, leaves_visit_offset, &visit,
                                           &stopped, &trap)) {
            *error = leaves_region_failure(self, trap);
            return false;
        }
        size_t halted = stopped.some ? stopped.value : 0;
        leaves_count(turn, (struct leaves_counted){
                               .rows_visited = visit.offsets.count + stopped.some,
                               .bindings_run = (size_t)visit.offsets.count * numbers.count + halted,
                           });
        if (stopped.some)
            *out = (struct leaves_update_option){};
        else
            *out = (struct leaves_update_option){true,
                                                 {.kind = LEAVES_UPDATE_OFFSETS, .offsets = visit.offsets}};
        return true;
    }
    for (size_t index = 0; index < self->kept.count; index++) {
        const struct rows_kept *kept = self->kept.at + index;
        if (kept->slots.count != 1 || kept->nested.count != 0) {
            *out = (struct leaves_update_option){};
            return true;
        }
        struct slot_id slot = kept->slots.at[0];
        struct leaves_row_refresh row = {
            .plan = &plan,
            .p = p,
            .kept = kept,
            .index = index,
            .fields = {true, instances_instances_plan_value_fields(previous, slot)},
            .values = &updates.values,
            .numbers = numbers,
        };
        struct bool_size_set_pair ready;
        struct trap trap;
        if (!rows_reading_with_bool(scope, (struct size_set){}, leaves_refresh_row, &row, &ready, &trap)) {
            *error = leaves_region_failure(self, trap);
            return false;
        }
        if (!ready.first) {
            *out = (struct leaves_update_option){};
            return true;
        }
        if (!size_set_equal(ready.second, *kept->reads))
            PUSH(&updates.changed_reads, {index, ready.second});
    }
    leaves_count(turn, (struct leaves_counted){
                           .rows_visited = self->kept.count,
                           .bindings_run = updates.values.count,
                       });
    if (projection && updates.changed_reads.count == 0) {
        if (!updates.bindings.count)
            UNREACHABLE("chunks_exact of zero width");
        size_t width = updates.bindings.count;
        size_t rows = updates.values.count / width;
        struct leaves_offsets visit = {&updates, projection, {}};
        for (size_t i = 0; i < projection->bases.count && i < rows; i++) {
            struct f64_list values = SUBLIST(updates.values, i * width, (i + 1) * width);
            struct u32_i16_i16_triple_option offset =
                leaves_refresh_displacement(&updates, projection->bases.at[i], values);
            if (!offset.some) {
                *out = (struct leaves_update_option){true, {.kind = LEAVES_UPDATE_FIELDS, .fields = updates}};
                return true;
            }
            PUSH(&visit.offsets, offset.value);
        }
        *out = (struct leaves_update_option){true, {.kind = LEAVES_UPDATE_OFFSETS, .offsets = visit.offsets}};
        return true;
    }
    *out = (struct leaves_update_option){true, {.kind = LEAVES_UPDATE_FIELDS, .fields = updates}};
    return true;
}

// leaves.rs:100-132
bool core_plan_rows_rows_publish_styles(const struct core_plan_rows_rows *self, struct leaves_refresh updates,
                                        struct core_turn *turn,
                                        const struct instances_instances_plan_value *previous,
                                        const struct rows_program *program, struct rows_patch *patch,
                                        struct rows_failure *error) {
    if (!updates.bindings.count)
        UNREACHABLE("chunks_exact of zero width");
    size_t width = updates.bindings.count;
    size_t rows = updates.values.count / width;
    size_t changed = 0;
    for (size_t index = 0; index < self->kept.count && index < rows; index++) {
        const struct rows_kept *kept = self->kept.at + index;
        struct f64_list values = SUBLIST(updates.values, index * width, (index + 1) * width);
        struct properties_field_plan_value_option_pair_list fields =
            properties_field_plan_value_option_pair_list_clone(
                instances_instances_plan_value_fields(previous, kept->slots.at[0]));
        for (size_t j = 0; j < width; j++) {
            size_t field = updates.bindings.at[j].first;
            fields.at[field].second =
                (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = values.at[j]}};
        }
        struct core_fault fault;
        if (!tree_publish_fields(turn, kept->slots.at[0], fields, previous, &patch->live, links_held,
                                 program->publish, program->publish_context, &fault)) {
            *error = rows_failure_from_core_fault(fault);
            return false;
        }
        if (changed < updates.changed_reads.count && updates.changed_reads.at[changed].first == index) {
            struct size_set reads = updates.changed_reads.at[changed].second;
            changed++;
            PUSH(&patch->kept, {kept->identity, {true, leaves_with_reads(kept, reads, kept->bytes)}});
        }
    }
    return true;
}

// Whether the previous fields of a row are the label's fields, in order.
static bool leaves_same_fields(struct properties_field_plan_value_option_pair_list fields,
                               struct properties_field_list expected) {
    if (fields.count != expected.count)
        return false;
    for (uint32_t i = 0; i < fields.count; i++)
        if (!properties_field_equal(fields.at[i].first, expected.at[i]))
            return false;
    return true;
}

static bool leaves_label_matches(const struct rows_kept *old, const struct core_turn *turn,
                                 const struct instances_instances_plan_value *previous,
                                 const struct retained_label *label) {
    if (old->slots.count != 1)
        return false;
    struct slot_id id = old->slots.at[0];
    struct u32_option declaration = core_turn_declaration(turn, id);
    return old->nested.count == 0 && !old->first_else && declaration.some
           && declaration.value == label->declaration && !core_turn_collection(turn, id)
           && leaves_same_fields(instances_instances_plan_value_fields(previous, id), label->fields);
}

struct leaves_label_row {
    struct retained_label *label;
    const struct plan *p;
    const struct instances_context_plan_value *context;
    const struct rows_kept *row;
    size_t index;
};

static bool leaves_label_row(void *context, struct core_eval_scope *scope, struct plan_value_option *out,
                             struct trap *error) {
    struct leaves_label_row *r = context;
    return retained_label_refresh(r->label, r->p, r->context, scope, &r->row->item, r->index, out, error);
}

// leaves.rs:135-269
bool core_plan_rows_rows_labels(const struct core_plan_rows_rows *self, const struct rows_program *program,
                                struct forest *forest, const struct plan *p, struct core_turn *turn,
                                struct slot_id parent, struct core_eval_scope *scope,
                                const struct instances_instances_plan_value *previous,
                                struct rows_patch_option *out, struct rows_failure *error) {
    struct retained_label_option found = forest_retained_label(forest, self->region, p);
    if (!found.some) {
        *out = (struct rows_patch_option){};
        return true;
    }
    struct retained_label label = found.value;
    EACH (old, self->kept) {
        if (!leaves_label_matches(old, turn, previous, &label)) {
            *out = (struct rows_patch_option){};
            return true;
        }
    }
    struct rows_patch patch = rows_patch_default();
    struct slot_id_slice_plan_value_option_triple_list edits = {};
    size_t total = self->bytes;
    const struct keyed_collection *current = core_turn_collection(turn, parent);
    if (!current) {
        *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_STALE_BASE});
        return false;
    }
    // Paths and invariant fields keep their original charge. If the row
    // overflows, render in declaration order to report the failing binding.
    for (size_t index = 0; index < self->kept.count; index++) {
        const struct rows_kept *row = self->kept.at + index;
        struct slot_id slot = row->slots.at[0];
        const struct keyed_row *old = keyed_collection_row(current, slot);
        if (!old) {
            *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_STALE_SLOT});
            return false;
        }
        struct leaves_label_row refresh = {&label, p, &self->context, row, index};
        struct plan_value_option_size_set_pair found_text;
        struct trap trap;
        if (!rows_reading_with_plan_value_option(scope, (struct size_set){}, leaves_label_row, &refresh,
                                                 &found_text, &trap)) {
            *error = leaves_region_failure(self, trap);
            return false;
        }
        size_t label_bytes;
        struct core_fault fault;
        if (!keyed_row_label_bytes(old, &label_bytes, &fault)) {
            *error = rows_failure_from_core_fault(fault);
            return false;
        }
        size_t text_bytes = found_text.first.some ? plan_value_text_len(&found_text.first.value) : 0;
        size_t bytes, budget, next;
        if (__builtin_sub_overflow(row->bytes, label_bytes, &bytes)
            || __builtin_add_overflow(bytes, text_bytes, &bytes)) {
            *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW});
            return false;
        }
        if (__builtin_sub_overflow(bytes, row->key_bytes, &budget)) {
            *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW});
            return false;
        }
        if (budget > MAX_STRING) {
            *out = (struct rows_patch_option){};
            return true;
        }
        struct slice key = format("{}/0", template_address(self->path, row->identity));
        if (__builtin_sub_overflow(total, row->bytes, &next) || __builtin_add_overflow(next, bytes, &next)) {
            *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW});
            return false;
        }
        total = next;
        PUSH(&edits, {slot, key, found_text.first});
        if (!size_set_equal(found_text.second, *row->reads)) {
            PUSH(&patch.kept, {row->identity, {true, leaves_with_reads(row, found_text.second, bytes)}});
        } else if (bytes != row->bytes) {
            PUSH(&patch.staged.row_bytes, {index, bytes});
        }
    }
    if (total > self->limit) {
        *error = leaves_region_failure(
            self, (struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}});
        return false;
    }
    patch.bytes = total;
    leaves_count(turn, (struct leaves_counted){.rows_visited = edits.count, .bindings_run = edits.count});
    bool updated;
    struct core_fault fault;
    if (!tree_update_labels(turn, parent, label.declaration, &edits, plan_value_text, &updated, &fault)) {
        *error = rows_failure_from_core_fault(fault);
        return false;
    }
    if (updated) {
        leaves_count(turn, (struct leaves_counted){.rows_reconciled = edits.count});
    } else {
        // A refused binding can remove the text field. Keep the exact value
        // and read set from this evaluation on the ordinary placement path.
        current = core_turn_collection(turn, parent);
        if (!current) {
            *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_STALE_BASE});
            return false;
        }
        struct tree_placed_plan_value_list placed_edits = {};
        EACH (edit, edits) {
            const struct keyed_row *current_row = keyed_collection_row(current, edit->first);
            struct plan_value_option test_id = {};
            struct bool_slice_option_pair_option role =
                current_row ? keyed_row_text_role(current_row) : (struct bool_slice_option_pair_option){};
            if (role.some && role.value.second.some)
                test_id = (struct plan_value_option){true, plan_value_str(role.value.second.value)};
            struct core_tree_node_plan_value node = {
                .row = {.key = edit->second, .text = edit->third, .test_id = test_id},
                .declaration = label.declaration,
                .kind = LAYOUT_KIND_TEXT,
            };
            struct tree_placed_plan_value placed = {
                .kind = TREE_PLACED_PLAN_VALUE_UPDATE,
                .update = {.id = edit->first, .node = node},
            };
            PUSH(&placed_edits, placed);
        }
        struct slot_id_list placed_ids = {};
        if (!rows_program_place(program, turn, parent, placed_edits, previous, &patch.live,
                                (struct slot_id_list){}, &placed_ids, &fault)) {
            *error = rows_failure_from_core_fault(fault);
            return false;
        }
    }
    *out = (struct rows_patch_option){true, patch};
    return true;
}

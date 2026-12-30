// engine/core-plan/src/state/append.rs
#include "../core-plan.h"

// append.rs:8-12
struct u32_option append_alias(const struct plan *p, size_t index) {
    struct page_projection_option derive = bytecode_page_derive(p, index);
    if (!derive.some)
        return (struct u32_option){};
    size_t cell = core_data_cell(p, derive.value.resource, RESOURCE_PART_VALUE);
    if (cell > UINT32_MAX)
        return (struct u32_option){};
    return (struct u32_option){true, (uint32_t)cell};
}

// append.rs:14-62
bool append_lengths(const struct plan *p, struct u8_list bytes, struct core_eval_step_list *steps,
                    uint32_t deriving) {
    if (!p->resource_pages.count)
        return false;
    bool patched = false;
    struct bytecode_instruction_bytecode_decode_error_result_list code = bytecode_instructions(bytes);
    uint32_t next = 0;
    struct size_set ends = {};
    EACH (step, *steps) {
        if (next >= code.count || !code.at[next].ok)
            return patched;
        const struct bytecode_instruction *load = &code.at[next++].value;
        if (load->op == OPCODE_MAP || load->op == OPCODE_FILTER)
            size_set_add(&ends, load->args.at[0]);
        if (load->op != OPCODE_LOAD_DERIVE && load->op != OPCODE_LOAD_RESOURCE)
            continue;
        // In `xs.map(x => rows).length`, the call consumes the map result.
        if (next >= code.count || !code.at[next].ok)
            return patched;
        const struct bytecode_instruction *call = &code.at[next].value;
        if (call->op != OPCODE_CALL || call->args.at[0] != STDLIB_LENGTH || size_set_has(ends, call->pc))
            continue;
        uint32_t id = load->args.at[0];
        size_t resource;
        struct size_option field = {};
        if (load->op == OPCODE_LOAD_RESOURCE && plan_pagination(p, id)) {
            resource = id;
        } else if (load->op == OPCODE_LOAD_DERIVE && id <= deriving) {
            // A forward alias must still record the wait in Image::derive.
            struct page_projection_option flat = bytecode_page_derive(p, id);
            if (!flat.some)
                continue;
            resource = flat.value.resource;
            field = (struct size_option){true, flat.value.field};
        } else {
            continue;
        }
        size_t cell = core_data_cell(p, resource, RESOURCE_PART_VALUE);
        if (cell <= UINT32_MAX) {
            core_eval_step_projected_length(step, (uint32_t)cell, (uint32_t)projection_length_index(field));
            patched = true;
        }
    }
    return patched;
}

// append.rs:64-70
const struct plan_value *append_committed(const struct plan *p, struct state_state *state, uint32_t id) {
    if (id >= state->derives.count || !state->derives.at[id].some)
        return nullptr;
    const struct derived *derived = &state->derives.at[id].value;
    if (!derived->alias.some)
        return nullptr;
    struct size_option resource = projection_resource_at(p->slots.count, derived->slot);
    if (!resource.some || !state->data)
        return nullptr;
    return projection_committed(state->data, resource.value, id);
}

// append.rs:80-117
bool append_appended(const struct rows_program *program, const struct plan *p, uint32_t region,
                     struct core_eval_scope *scope, struct template_kept *kept,
                     struct occurrences_option *out, struct trap *error) {
    if (!program->member_questions.some) {
        *out = (struct occurrences_option){};
        return true;
    }
    struct book *book = program->member_questions.value.first;
    struct size_core_data_question_map questions = program->member_questions.value.second;
    struct size_option len = kept->unique_len(kept->self, true);
    struct projection_landing_option landing = projection_landing(book, p, region, questions, len);
    if (!landing.some) {
        *out = (struct occurrences_option){};
        return true;
    }
    if (!delivered_own(plan_code_at(p, p->regions.at[region].key))) {
        *out = (struct occurrences_option){};
        return true;
    }
    if (landing.value.append.some && len.some) {
        struct plan_value_list suffix = landing.value.append.value.first;
        size_t bytes = landing.value.append.value.second;
        struct forest *forest;
        TRY(tabs_forest(cells_authored(program->program), &forest, error));
        struct occurrences_option found;
        TRY(forest_appended(forest, region, p, scope, kept, len.value, bytes, suffix, &found, error));
        if (found.some) {
            struct size_set *reads = scope->reads(scope->self);
            if (reads)
                size_set_add(reads, landing.value.cell);
            size_t total = bytes;
            EACH (entry, found.value.keyed)
                total += entry->second.bytes;
            key_charges_record(landing.value.keys, region, total);
            *out = found;
            return true;
        }
    }
    // A new head or a remounted subject establishes its own complete key charge.
    struct template_fresh fresh = {0};
    struct template_kept fresh_kept = template_fresh_as_template_kept(&fresh);
    struct occurrences found;
    TRY(program->links.occurrences(program->program, p, region, scope, &fresh_kept, &found, error));
    size_t total = 0;
    EACH (entry, found.keyed)
        total += entry->second.bytes;
    key_charges_record(landing.value.keys, region, total);
    *out = (struct occurrences_option){true, found};
    return true;
}

// append.rs:120-133
bool rows_program_occurrences(const struct rows_program *self, const struct plan *p, uint32_t region,
                              struct core_eval_scope *scope, struct template_kept *kept,
                              struct occurrences *out, struct trap *error) {
    if (self->page_append) {
        struct occurrences_option items;
        TRY(self->page_append(self, p, region, scope, kept, &items, error));
        if (items.some) {
            *out = items.value;
            return true;
        }
    }
    return self->links.occurrences(self->program, p, region, scope, kept, out, error);
}

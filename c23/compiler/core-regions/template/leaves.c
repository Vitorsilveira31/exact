// engine/core-regions/src/template/leaves.rs
#include "../core-regions.h"

static struct u32_option forest_stateless_row(struct forest *self, uint32_t region, const struct plan *p);
static struct u32_option forest_stateless_leaf(struct forest *self, uint32_t region, const struct plan *p);

// leaves.rs:16-28
// True if only the item and its ordinal can affect a field.
bool forest_invariant(struct u8_list body) {
    struct bytes_reader r = bytes_reader_new(body);
    for (;;) {
        struct opcode_u64_x3_pair step = {};
        struct trap ignored = {};
        if (!steps_instruction(&r, &step, &ignored))
            return false;
        switch (step.first) {
        case OPCODE_NUMBER:
        case OPCODE_STR:
        case OPCODE_BOOL:
        case OPCODE_NONE:
        case OPCODE_UNIT:
        case OPCODE_FIELD:
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_NEG:
        case OPCODE_REM:
            break;
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_INDEX:
            if (step.second.at[0] != 0)
                return false;
            break;
        case OPCODE_RETURN:
            return bytes_reader_is_empty(&r);
        default:
            return false;
        }
    }
}

// leaves.rs:30-36
static struct u32_option forest_stateless_row(struct forest *self, uint32_t region, const struct plan *p) {
    if (region >= p->regions.count || !p->regions.at[region].arms.len)
        return (struct u32_option){};
    uint32_t arm = p->regions.at[region].arms.start;
    // A fast path can replay only a row that passed ordinary entry.
    if (!forest_checked(self, arm))
        return (struct u32_option){};
    struct u32_option id =
        template_single_node(self, (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = arm});
    if (!id.some || forest_scoped(self, arm))
        return (struct u32_option){};
    return id;
}

// leaves.rs:41-82
// A stationary wrapper can stay empty when its only conditional still selects the empty else arm. The
// wrapper's fields must be independent of the changing cells.
struct empty_guard_option forest_empty_guard(struct forest *self, uint32_t region, const struct plan *p) {
    struct u32_option stateless = forest_stateless_row(self, region, p);
    if (!stateless.some)
        return (struct empty_guard_option){};
    uint32_t id = stateless.value;
    struct schedule_site_option site =
        template_only_site(&self->tree, (struct schedule_group){SCHEDULE_GROUP_NODE, .node = id});
    if (!site.some || site.value.kind != SCHEDULE_SITE_BRANCH)
        return (struct empty_guard_option){};
    uint32_t branch = site.value.branch;
    const struct regions_row *guard = &p->regions.at[branch];
    if (guard->kind != REGION_KIND_WHEN
        || (guard->arms.len > 1
            && topology_children(&self->tree,
                                 (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = guard->arms.start + 1})
                   .count))
        return (struct empty_guard_option){};
    struct nodes_row node = plan_node(p, id);
    for (uint32_t b = node.bindings.start; b < node.bindings.start + node.bindings.len; b++) {
        if (!forest_invariant(plan_code_at(p, plan_binding(p, b).expr)))
            return (struct empty_guard_option){};
    }
    // Only pure reads may be probed before the ordinary render.
    struct bytes_reader code = bytes_reader_new(plan_code_at(p, guard->subject));
    while (!bytes_reader_is_empty(&code)) {
        struct opcode_u64_x3_pair step = {};
        struct trap ignored = {};
        if (!steps_instruction(&code, &step, &ignored))
            return (struct empty_guard_option){};
        switch (step.first) {
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_INDEX:
        case OPCODE_LOAD_SLOT:
        case OPCODE_NUMBER:
        case OPCODE_BOOL:
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_REM:
        case OPCODE_NEG:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_LT:
        case OPCODE_LE:
        case OPCODE_GT:
        case OPCODE_GE:
        case OPCODE_NOT:
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_BIND_LOCAL:
        case OPCODE_LOAD_LOCAL:
        case OPCODE_DROP_LOCAL:
        case OPCODE_RETURN:
            break;
        default:
            return (struct empty_guard_option){};
        }
    }
    struct core_regions_region exec = {};
    struct trap ignored = {};
    if (!forest_region_exec(self, p, branch, &exec, &ignored))
        return (struct empty_guard_option){};
    if (exec.subject.kind == EXEC_BODY_LITERAL)
        return (struct empty_guard_option){};
    return (struct empty_guard_option){
        true, {.region = region, .subject = exec.subject, .scratch = {}, .reads = {}}};
}

// leaves.rs:84-93
static struct u32_option forest_stateless_leaf(struct forest *self, uint32_t region, const struct plan *p) {
    struct u32_option id = forest_stateless_row(self, region, p);
    if (!id.some)
        return (struct u32_option){};
    if (topology_children(&self->tree, (struct schedule_group){SCHEDULE_GROUP_NODE, .node = id.value}).count
        || plan_node(p, id.value).handlers.len || p->theme.count)
        return (struct u32_option){};
    return id;
}

// leaves.rs:95-123
struct leaves_styles_option forest_retained_styles(struct forest *self, uint32_t region,
                                                   const struct plan *p) {
    struct u32_option id = forest_stateless_leaf(self, region, p);
    if (!id.some)
        return (struct leaves_styles_option){};
    struct field_run entry = {};
    struct trap ignored = {};
    if (!forest_ensure_node(self, p, id.value, &entry, &ignored))
        return (struct leaves_styles_option){};
    struct field_entry_u32_list raw_fields = tree_declarations_u32_fields(&self->nodes, entry);
    struct properties_field_u32_exec_body_option_triple_list fields = {};
    struct size_list dynamic = {};
    bool layout = false;
    for (uint32_t i = 0; i < raw_fields.count; i++) {
        const struct field_entry_u32 *fe = &raw_fields.at[i];
        if (fe->field.kind != PROPERTIES_FIELD_STYLE && fe->field.kind != PROPERTIES_FIELD_HOST_STYLE)
            return (struct leaves_styles_option){};
        struct exec_body_option steps = {};
        if (!forest_invariant(plan_code_at(p, plan_binding(p, fe->binding).expr))) {
            layout |= fe->field.kind == PROPERTIES_FIELD_STYLE;
            PUSH(&dynamic, (size_t)i);
            const struct exec_body *body = step_arena_entry(&self->bodies, fe->body);
            if (!body)
                return (struct leaves_styles_option){};
            steps = (struct exec_body_option){true, exec_body_clone(body)};
        }
        PUSH(&fields, {fe->field, fe->binding, steps});
    }
    if (!layout)
        return (struct leaves_styles_option){};
    return (struct leaves_styles_option){
        true, {.region = region, .fields = fields, .dynamic = dynamic, .scratch = {}}};
}

// leaves.rs:136-170
struct retained_label_option forest_retained_label(struct forest *self, uint32_t region,
                                                   const struct plan *p) {
    struct u32_option id = forest_stateless_leaf(self, region, p);
    if (!id.some)
        return (struct retained_label_option){};
    const struct regions_row *spec = &p->regions.at[region];
    if (spec->kind != REGION_KIND_EACH || forest_arm_slots(self, spec->arms.start).count)
        return (struct retained_label_option){};
    struct field_run entry = {};
    struct trap ignored = {};
    if (!forest_ensure_node(self, p, id.value, &entry, &ignored))
        return (struct retained_label_option){};
    if (entry.kind != LAYOUT_KIND_TEXT)
        return (struct retained_label_option){};
    bool has_text = false;
    struct u32_exec_body_pair text = {};
    struct properties_field_list fields = {};
    struct field_entry_u32_list raw_fields = tree_declarations_u32_fields(&self->nodes, entry);
    for (uint32_t i = 0; i < raw_fields.count; i++) {
        const struct field_entry_u32 *fe = &raw_fields.at[i];
        if (fe->field.kind == PROPERTIES_FIELD_TEXT) {
            if (has_text)
                return (struct retained_label_option){};
            const struct exec_body *body = step_arena_entry(&self->bodies, fe->body);
            if (!body)
                return (struct retained_label_option){};
            text = (struct u32_exec_body_pair){fe->binding, exec_body_clone(body)};
            has_text = true;
        } else {
            if (!delivered_own(plan_code_at(p, plan_binding(p, fe->binding).expr)))
                return (struct retained_label_option){};
            if (!properties_field_unsets_on_refusal(fe->field))
                PUSH(&fields, fe->field);
        }
    }
    if (!has_text)
        return (struct retained_label_option){};
    return (struct retained_label_option){
        true, {.region = region, .declaration = id.value, .fields = fields, .text = text, .scratch = {}}};
}

// leaves.rs:174-190
bool retained_label_refresh(struct retained_label *self, const struct plan *p,
                            const struct instances_context_plan_value *context, struct core_eval_scope *scope,
                            const struct plan_value *item, size_t index, struct plan_value_option *out,
                            struct trap *error) {
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, self->region}, item, index);
    frame.context = instances_context_plan_value_clone(context);
    struct core_eval_scope view = core_regions_item_as_core_eval_scope(&frame);
    struct plan_value value = {};
    struct trap refusal = {};
    bool ok = exec_body_run_with(&self->text.second, &self->scratch, p, &view, &value, &refusal);
    struct plan_value_trap_result result = {.ok = ok};
    if (ok)
        result.value = value;
    else
        result.error = refusal;
    struct trap gated_error = {};
    if (!gated_binding_value(result, true, exec_body_return_pc(&self->text.second), out, &gated_error)) {
        *error = trap_at(gated_error, (struct read_site){READ_SITE_BINDING, .binding = self->text.first});
        return false;
    }
    return true;
}

// leaves.rs:201-220
bool empty_guard_still_empty(struct empty_guard *self, const struct plan *p, struct core_regions_item *frame,
                             size_t index) {
    struct siblings_plan_value_mut_size_set_mut_pair_option siblings =
        frame->outer->siblings(frame->outer->self);
    if (!siblings.some)
        return false;
    struct size_set *prior = siblings_plan_value_guard_reads(siblings.value.first, index);
    if (!prior)
        return false;
    if (!frame->value)
        UNREACHABLE("keyed item");
    return empty_guard_unchanged(self, p, frame->outer, frame->value, index, *prior);
}

// leaves.rs:224-242
bool empty_guard_unchanged(struct empty_guard *self, const struct plan *p, struct core_eval_scope *scope,
                           const struct plan_value *item, size_t index, struct size_set prior) {
    struct size_set *outer = scope->reads(scope->self);
    if (!outer)
        return false;
    SWAP(outer, &self->reads);
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, self->region}, item, index);
    struct core_eval_scope view = core_regions_item_as_core_eval_scope(&frame);
    struct plan_value value = {};
    struct trap error = {};
    bool ok = exec_body_run_with(&self->subject, &self->scratch, p, &view, &value, &error);
    struct size_set *after = scope->reads(scope->self);
    if (!after)
        UNREACHABLE("reads of the scope");
    SWAP(after, &self->reads);
    // A short circuit can change the subscriptions even when the guard stays false. Leave the
    // caller's reads intact for a normal replay.
    bool keep = ok && value.kind == PLAN_VALUE_BOOL && !value.bool_ && size_set_equal(self->reads, prior);
    self->reads.count = 0;
    return keep;
}

// leaves.rs:262-265
// Projection setup preserves field order and skips unsupported bindings.
bool leaves_styles_prepared(const struct leaves_styles *self, struct u32_number_evaluator_pair_list numbers) {
    if (!numbers.count || self->dynamic.count != numbers.count)
        return false;
    for (uint32_t i = 0; i < numbers.count; i++) {
        if (self->fields.at[self->dynamic.at[i]].second != numbers.at[i].first)
            return false;
    }
    return true;
}

// leaves.rs:269-296
// A complete projection has one prepared expression per binding, in order. On early exit, report how many
// bindings ran on the unfinished row.
bool leaves_styles_refresh_numbers(const struct leaves_styles *self, const struct plan *p,
                                   struct core_eval_scope *scope, struct plan_value_ref_list items,
                                   struct u32_number_evaluator_pair_list numbers,
                                   bool (*visit)(void *context, size_t, struct f64_list), void *context,
                                   struct size_option *out, struct trap *error) {
    struct plan_value unit = {.kind = PLAN_VALUE_UNIT};
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, self->region}, &unit, 0);
    struct f64_list values = {};
    for (size_t index = 0; index < items.count; index++) {
        const struct plan_value *item = items.at[index];
        values.count = 0;
        frame.index = (struct size_option){true, index};
        frame.value = item;
        EACH (number, numbers) {
            struct core_eval_scope view = core_regions_item_as_core_eval_scope(&frame);
            struct plan_value value = {};
            struct trap refusal = {};
            if (!number->second.call(number->second.context, p, &view, item, &value, &refusal)) {
                *error = trap_at(refusal, (struct read_site){READ_SITE_BINDING, .binding = number->first});
                return false;
            }
            if (value.kind != PLAN_VALUE_NUMBER) {
                *out = (struct size_option){true, values.count + 1};
                return true;
            }
            PUSH(&values, bits_double(action_held_bits(value.number)));
        }
        if (!visit(context, index, values)) {
            *out = (struct size_option){true, values.count};
            return true;
        }
    }
    *out = (struct size_option){};
    return true;
}

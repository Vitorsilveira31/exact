// contract/lower/src/stmts.rs
#include "lower.h"

// One self-update of a record, as the merge collects it: its statement's index, the base it
// starts from, its overrides, and the spans of the expression and of the statement.
struct stmt_update {
    size_t index;
    const struct expr *base;
    struct expr_list fields;
    struct syntax_span value_span;
    struct syntax_span store_span;
};
LIST(stmt_update_list, struct stmt_update);
MAP(stmt_group_map, struct slice, struct stmt_update_list, slice_order);
MAP(stmt_choice_map, size_t, struct stmt, size_order);
MAP(stmt_edit_map, size_t, struct stmt_list, size_order);

// One `showPane` or `hidePane` call of an action.
struct pane_call {
    struct slice name;
    struct expr split;
};
LIST(pane_call_list, struct pane_call);

struct lookup_context {
    const struct types_scope *scope;
};

static struct expr *stmts_boxed(struct expr value) {
    return BOX(value);
}

static bool block_is_slot(void *context, struct slice name) {
    const struct lookup_context *lookup = context;
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(lookup->scope, name);
    return found.some && found.value.first.kind == REF_SLOT;
}

static uint32_t merge_shape_size(const struct types_shapes *shapes, struct slice shape) {
    struct slice_types_ty_pair_list *fields = slice_slice_types_ty_pair_list_map_get(shapes->map, shape);
    if (!fields)
        UNREACHABLE("the record shape has fields");
    return fields->count;
}

// Whether the fields of the updates, in their order, follow the declaration order of `shape`.
static bool merge_fields_in_order(const struct types_shapes *shapes, struct slice shape,
                                  struct stmt_update_list updates) {
    bool seen = false;
    size_t previous = 0;
    EACH (update, updates) {
        EACH (field, update->fields) {
            if (field->kind != EXPR_NAMED_ARG)
                UNREACHABLE("a record update field is named");
            struct size_types_ty_ref_pair_option found =
                types_shapes_field(shapes, shape, field->named_arg.name);
            if (!found.some)
                UNREACHABLE("the record shape has the field");
            if (seen && previous > found.value.first)
                return false;
            previous = found.value.first;
            seen = true;
        }
    }
    return true;
}

static struct stmt_list_option stmt_apply_edits(struct stmt_list body, struct stmt_edit_map *edits,
                                                size_t *step);

// The mutation that receives `name`, a local module's operation called as a statement.
// stmts.rs:23-32
struct u32_option stmts_local_effect(const struct plan *plan, struct slice name) {
    const struct modules_row *module = plan_module_named(plan, name);
    if (!module || !slice_starts(plan_str(plan, module->package), TEXT("local/")))
        return (struct u32_option){};
    for (uint32_t i = 0; i < plan->mutations.count; i++) {
        if (slice_equal(plan_str(plan, plan->mutations.at[i].name), EFFECTS))
            return (struct u32_option){true, i};
    }
    UNREACHABLE("the action declared its effect receiver");
}

// Combine self-updates after analysis has proved their fields disjoint (LLP 1249 D3).
// stmts.rs:36-150
struct stmt_list stmts_merge_updates(struct stmt_list body, const struct types_shapes *shapes,
                                     bool (*is_slot)(void *context, struct slice), void *context) {
    struct stmt_ref_list steps = calls_straight_line(body);
    struct stmt_choice_map choices = {};
    for (size_t i = 0; i < steps.count; i++) {
        struct stmt_option choice = calls_field_choice(steps.at[i], is_slot, context);
        if (choice.some)
            stmt_choice_map_put(&choices, i, choice.value);
    }

    struct stmt_group_map groups = {};
    for (size_t i = 0; i < steps.count; i++) {
        struct stmt *chosen = stmt_choice_map_get(choices, i);
        const struct stmt *stmt = chosen ? chosen : steps.at[i];
        if (stmt->kind != STMT_ASSIGN)
            continue;
        struct expr_ref_expr_list_pair_option self_update =
            calls_self_update(stmt->assign.target, &stmt->assign.expr, is_slot, context);
        if (!self_update.some)
            continue;
        struct stmt_update_list *updates = stmt_group_map_entry(&groups, stmt->assign.target, NULL);
        PUSH(updates, ((struct stmt_update){i, self_update.value.first, self_update.value.second,
                                            expr_span(&stmt->assign.expr), stmt_span(stmt)}));
    }
    RETAIN(entry, &groups, entry->value.count > 1);
    if (!groups.count)
        return body;

    struct stmt_edit_map edits = {};
    EACH (group, groups) {
        struct stmt_update_list updates = group->value;
        const struct stmt_update *last_update = &updates.at[updates.count - 1];
        size_t last = last_update->index;
        struct syntax_span store = last_update->store_span;
        struct slice_option shape = types_shapes_record_update_shape(shapes, last_update->value_span);
        // Record construction evaluates in declaration order. Only adjacent
        // updates already in that order can use their expressions directly.
        bool as_is = last + 1 == updates.at[0].index + updates.count && shape.some
                     && merge_fields_in_order(shapes, shape.value, updates);

        struct expr_list fields = {};
        EACH (update, updates) {
            struct stmt_list *at = stmt_edit_map_entry(&edits, update->index, NULL);
            EACH (arg, update->fields) {
                if (as_is) {
                    PUSH(&fields, expr_clone(arg));
                    continue;
                }
                if (arg->kind != EXPR_NAMED_ARG)
                    UNREACHABLE("a record update field is named");
                struct slice name = format("@field{}_{}", update->index, at->count);
                PUSH(at,
                     ((struct stmt){.kind = STMT_LET,
                                    .let = {name, expr_clone(arg->named_arg.value), arg->named_arg.span}}));
                struct expr ident = {.kind = EXPR_IDENT, .ident = {name, arg->named_arg.span}};
                PUSH(&fields, ((struct expr){.kind = EXPR_NAMED_ARG,
                                             .named_arg = {arg->named_arg.name, stmts_boxed(ident),
                                                           arg->named_arg.span}}));
            }
        }

        struct expr expr;
        if (shape.some && merge_shape_size(shapes, shape.value) == fields.count)
            expr = (struct expr){.kind = EXPR_CALL, .call = {shape.value, fields, last_update->value_span}};
        else
            expr = (struct expr){.kind = EXPR_RECORD_UPDATE,
                                 .record_update = {stmts_boxed(expr_clone(last_update->base)), fields,
                                                   last_update->value_span}};
        struct stmt_list *list = stmt_edit_map_get(edits, last);
        if (!list)
            UNREACHABLE("a group replaces its last statement");
        PUSH(list, ((struct stmt){.kind = STMT_ASSIGN, .assign = {group->key, expr, store}}));
    }
    // Number leaves as straight_line does. Only open a call if a replacement
    // needs its bindings. Other calls keep their own scope and Lean callee.
    size_t step = 0;
    struct stmt_list_option out = stmt_apply_edits(body, &edits, &step);
    if (!out.some)
        UNREACHABLE("a group replaces at least one statement");
    return out.value;
}

static struct stmt_list_option stmt_apply_edits(struct stmt_list body, struct stmt_edit_map *edits,
                                                size_t *step) {
    struct stmt_list_option out = {};
    for (uint32_t i = 0; i < body.count; i++) {
        const struct stmt *stmt = &body.at[i];
        struct stmt_list_option change = {};
        if (stmt->kind == STMT_CALL) {
            change = stmt_apply_edits(stmt->call.body, edits, step);
        } else {
            change.some = stmt_edit_map_remove(edits, *step, &change.value);
            (*step)++;
        }
        if (change.some) {
            if (!out.some)
                out = (struct stmt_list_option){true, stmt_list_clone(SUBLIST(body, 0, i))};
            EXTEND(&out.value, change.value);
        } else if (out.some) {
            PUSH(&out.value, stmt_clone(stmt));
        }
    }
    return out;
}

// stmts.rs:153-184
bool lower_lowerer_action_body(struct lower_lowerer *self, uint32_t action, struct stmt_list body,
                               const struct types_scope *scope, struct lower_error *error) {
    uint32_t first_write = self->sites ? self->sites->writes.count : 0;
    if (self->origin)
        origin_state_set_action(self->origin, action);
    struct asm_ asm_ = asm__new();
    struct invocation *invocation = u32_invocation_map_get(self->list_actions.actions, action);
    if (invocation)
        invocation_start(*invocation, &asm_);
    if (self->sites)
        self->sites->current_action = (struct u32_option){true, action};
    uint16_t locals = 0;
    bool ok = lower_lowerer_block(self, action, &asm_, body, scope, &locals, (struct size_option){}, error);
    if (self->sites)
        self->sites->current_action = (struct u32_option){};
    if (!ok)
        return false;
    struct plan_code code = plan_builder_code(&self->b, asm_);
    if (self->sites) {
        // The runtime identifies a write by its action and instruction offset.
        for (uint32_t i = first_write; i < self->sites->writes.count; i++)
            self->sites->writes.at[i].first |= (uint64_t)action << 32;
    }
    plan_builder_set_action_body(&self->b, action, code);
    return true;
}

// The slot a state's or a mutation's name writes.
// stmts.rs:187-196
uint32_t lower_lowerer_slot_named(struct lower_lowerer *self, struct slice name) {
    struct size_size_result *found = slice_size_size_result_map_get(self->slot_names, name);
    if (!found)
        UNREACHABLE("the type pass resolved it");
    if (found->ok)
        return self->slots.at[found->value];
    return self->mutation_slots.at[found->error];
}

// Lower a block of statements in `scope`. Each `let` is evaluated once
// where it stands and read from the locals stack by the statements
// after it; the block drops its locals before control leaves it.
// stmts.rs:201-265
bool lower_lowerer_block(struct lower_lowerer *self, uint32_t action, struct asm_ *asm_,
                         struct stmt_list stmts, const struct types_scope *scope, uint16_t *locals,
                         struct size_option call_params, struct lower_error *error) {
    // The enclosing block already considered every expanded call.
    struct stmt_list list = stmts;
    if (!call_params.some) {
        struct lookup_context lookup = {scope};
        list = stmts_merge_updates(stmts, &self->types->shapes, block_is_slot, &lookup);
    }
    struct types_scope local_scope = types_scope_clone(scope);
    uint32_t bound = 0;
    for (uint32_t i = 0; i < list.count; i++) {
        const struct stmt *stmt = &list.at[i];
        if (stmt->kind == STMT_LET) {
            struct slice name = stmt->let.name;
            const struct expr *value = &stmt->let.expr;
            // Expanded calls start with a let for each capture and argument.
            // Collection write sites address those locals outside the plan.
            if (i < (call_params.some ? call_params.value : 0) && !self->origin) {
                struct ref_types_ty_ref_pair_option binding =
                    expr_immutable_binding(self, value, &local_scope, *locals);
                if (binding.some) {
                    types_scope_push(
                        &local_scope,
                        LIST_OF(struct slice_ref_types_ty_triple_list,
                                ((struct slice_ref_types_ty_triple){name, binding.value.first,
                                                                    types_ty_clone(binding.value.second)})));
                    continue;
                }
            }
            struct types_ty ty;
            TRY(expr_compile(self, asm_, value, &local_scope, locals, &ty, error));
            asm__bind_local(asm_);
            uint16_t at;
            TRY(error_next_local(locals, expr_span(value), &at, error));
            types_scope_push(&local_scope,
                             LIST_OF(struct slice_ref_types_ty_triple_list,
                                     ((struct slice_ref_types_ty_triple){
                                         name, (struct ref){.kind = REF_LOCAL, .local = at}, ty})));
            bound++;
            continue;
        }
        if (stmt->kind == STMT_COMMAND) {
            struct slice name = stmt->command.name;
            const struct expr_list *args = &stmt->command.args;
            size_t *index = slice_size_map_get(self->action_names, name);
            if (index && size_size_map_has(self->components.active_action_prop_types, *index)) {
                for (uint32_t a = 0; a < args->count; a++) {
                    struct types_ty ignored;
                    TRY(expr_compile(self, asm_, &args->at[a], &local_scope, locals, &ignored, error));
                }
                uint16_t count;
                TRY(stmts_arguments(args->count, stmt->command.span, &count, error));
                asm__call_action_prop(asm_, self->actions.at[*index], count);
                continue;
            }
            const struct types_shapes *shapes = &self->types->shapes;
            if (types_shapes_named_origin_add(shapes, stmt->command.span)
                && stmts_uses_write_id(SUBLIST(list, i + 1, list.count), stmt->command.span, shapes)) {
                TRY(lower_lowerer_origin_write(self, asm_, *args, stmt->command.span, &local_scope, *locals,
                                               true, error));
                uint16_t at;
                TRY(error_next_local(locals, stmt->command.span, &at, error));
                types_scope_push_write_id(&local_scope, stmt->command.span, at);
                bound++;
                continue;
            }
        }
        TRY(lower_lowerer_stmt(self, action, asm_, stmt, &local_scope, locals, error));
    }
    for (uint32_t k = 0; k < bound; k++) {
        (*locals)--;
        asm__drop_local(asm_);
    }
    return true;
}

// stmts.rs:267-275
void lower_lowerer_record_host_call(struct lower_lowerer *self, uint32_t action, const struct asm_ *asm_,
                                    struct syntax_span span) {
    if (!self->sites || !self->sites->commands.some)
        return;
    struct u32_size_pair key = {action, asm__position(asm_)};
    u32_size_pair_syntax_span_map_put(&self->sites->commands.value, key, span);
}

// stmts.rs:277-283
bool lower_lowerer_has_local_effect(struct lower_lowerer *self, struct stmt_list body) {
    const struct plan *plan = plan_builder_plan(&self->b);
    EACH (m, plan->modules) {
        if (slice_starts(plan_str(plan, m->package), TEXT("local/"))
            && inline_commands(body, plan_str(plan, plan_source(plan, m->source)->name)))
            return true;
    }
    return false;
}

// The slot that holds the person's choice to hide this split's pane.
// stmts.rs:286-323
bool lower_lowerer_pane_slot(struct lower_lowerer *self, struct slice call, const struct expr *split,
                             struct syntax_span span, uint32_t *out, struct lower_error *error) {
    size_t *found = NULL;
    if (split->kind == EXPR_STR)
        found = slice_size_map_get(self->types->shapes.route_splits, split->str.text);
    if (!found) {
        struct slice message = format("{} needs the literal name of a declared split", call);
        return error_err(TEXT("type-argument"), message, span, error);
    }
    size_t index = *found;
    if (self->sites && !self->sites->pane_choice.some)
        self->sites->pane_choice = (struct slice_syntax_span_pair_option){true, {call, span}};
    // The system's own controls hide any list, so one call gives every split its choice.
    if (!plan_pane_slots(plan_builder_plan(&self->b)).count) {
        struct types_ty bool_ty = {.kind = TYPES_TY_BOOL};
        uint32_t boolean;
        TRY(lower_lowerer_ty_id(self, &bool_ty, &boolean, error));
        struct plan_value off = {.kind = PLAN_VALUE_BOOL, .bool_ = false};
        struct plan_code shown = plan_builder_constant(&self->b, &off);
        for (uint32_t row = 0; row < self->types->shapes.route_splits.count; row++) {
            struct slice name = format("{}{}", PLAN_PANE_HIDDEN, row);
            plan_builder_slot(&self->b, name, boolean, shown);
            if (self->sites)
                PUSH(&self->sites->slots, ((struct sites_declared){.name = name, .span = span}));
        }
    }
    struct size_u32_pair_list slots = plan_pane_slots(plan_builder_plan(&self->b));
    bool present = false;
    uint32_t slot = 0;
    for (uint32_t k = 0; k < slots.count && !present; k++) {
        if (slots.at[k].first == index) {
            slot = slots.at[k].second;
            present = true;
        }
    }
    if (!present)
        UNREACHABLE("the split has a pane slot");
    *out = slot;
    return true;
}

static bool pane_call_collect(void *context, struct slice name, struct expr_list args) {
    struct pane_call_list *calls = context;
    if (slice_in(name, "showPane", "hidePane") && args.count == 1)
        PUSH(calls, ((struct pane_call){name, expr_clone(&args.at[0])}));
    return false;
}

// The panes that an action shows or hides are among its writes.
// stmts.rs:326-342
bool lower_lowerer_pane_writes(struct lower_lowerer *self, struct stmt_list body, struct u32_list *writes,
                               struct lower_error *error) {
    struct pane_call_list calls = {};
    inline_any_command(body, pane_call_collect, &calls);
    EACH (call, calls) {
        uint32_t slot;
        TRY(lower_lowerer_pane_slot(self, call->name, &call->split, expr_span(&call->split), &slot, error));
        PUSH(writes, slot);
    }
    return true;
}

// contract/lower/src/stmts.rs
#include "lower.h"

static bool lower_lowerer_emit_command(struct lower_lowerer *self, struct asm_ *asm_, uint32_t action,
                                       struct slice name, size_t argc, struct syntax_span span,
                                       struct lower_error *error);

// stmts.rs:346-378
void lower_lowerer_local_write(struct lower_lowerer *self, const struct ast_action *action, uint32_t instance,
                               struct u32_list *writes) {
    if (!lower_lowerer_has_local_effect(self, action->body))
        return;
    const struct plan *plan = plan_builder_plan(&self->b);
    bool found = false;
    uint32_t slot = 0;
    EACH (m, plan->mutations) {
        if (slice_equal(plan_str(plan, m->name), EFFECTS)) {
            slot = m->slot;
            found = true;
            break;
        }
    }
    if (!found) {
        uint32_t unit = plan_builder_primitive(&self->b, TYPE_KIND_UNIT);
        uint32_t ty = plan_builder_option(&self->b, unit);
        struct plan_value none = {.kind = PLAN_VALUE_OPTION};
        struct plan_code init = plan_builder_constant(&self->b, &none);
        slot = plan_builder_slot(&self->b, EFFECTS, ty, init);
        if (self->sites)
            PUSH(&self->sites->slots, ((struct sites_declared){
                                          .name = EFFECTS,
                                          .span = action->span,
                                          .instance = instance,
                                      }));
        uint32_t mutation = plan_builder_mutation(&self->b, EFFECTS, slot, unit);
        plan_builder_set_mutation_mode(&self->b, mutation, GENERATED_MUTATION_MODE_PARALLEL);
    }
    PUSH(writes, slot);
}

// stmts.rs:380-397
static bool lower_lowerer_emit_command(struct lower_lowerer *self, struct asm_ *asm_, uint32_t action,
                                       struct slice name, size_t argc, struct syntax_span span,
                                       struct lower_error *error) {
    uint16_t count;
    if (!stmts_arguments(argc, span, &count, error))
        return false;
    lower_lowerer_record_host_call(self, action, asm_, span);
    struct u32_option mutation = stmts_local_effect(plan_builder_plan(&self->b), name);
    if (mutation.some) {
        asm__send(asm_, mutation.value, plan_builder_str(&self->b, name), count);
        return true;
    }
    self->sets_locale |= slice_is(name, "setLocale");
    asm__command(asm_, plan_builder_str(&self->b, name), count);
    return true;
}

// The refusal of a `then=` whose action does not take the values it is given (`name` is as written).
static bool command_then_refuse(struct slice name, bool moves, bool selects, struct syntax_span span,
                                struct lower_error *error) {
    if (moves)
        return error_err(TEXT("type-motion"),
                         format("`then=` runs an action with the values it is given: declare `action {}()`, "
                                "or one parameter for each value",
                                name),
                         span, error);
    if (selects)
        return error_err(
            TEXT("type-set-selection-range"),
            format("`then=` runs an action with the values it is given, then the outcome and the range "
                   "that the field has selected: declare `action {}(…, outcome: string, start: number, "
                   "end: number)` with one parameter for each value",
                   name),
            span, error);
    return error_err(
        TEXT("type-scroll-into-view"),
        format("`then=` runs an action with the values it is given and then how the scroll ended: "
               "declare `action {}(…, outcome: string)` with one parameter for each value",
               name),
        span, error);
}

// stmts.rs:400-455
bool lower_lowerer_command_then(struct lower_lowerer *self, struct slice command, uint32_t action,
                                struct asm_ *asm_, struct slice_expr_list_syntax_span_triple arg4,
                                const struct types_scope *scope, uint16_t *locals,
                                struct lower_error *error) {
    static const struct types_ty SELECTION_RESULT[] = {
        {.kind = TYPES_TY_STRING}, {.kind = TYPES_TY_NUMBER}, {.kind = TYPES_TY_NUMBER}};
    static const struct types_ty REVEAL_RESULT[] = {{.kind = TYPES_TY_STRING}};
    struct slice name = arg4.first;
    struct expr_list held = arg4.second;
    struct syntax_span span = arg4.third;
    bool selects = slice_is(command, "setSelectionRange");
    bool moves = slice_is(command, "motion");
    struct slice prefix = moves ? MOTION_THEN : selects ? SELECTION_THEN : REVEAL_THEN;
    const struct types_ty *result = moves ? NULL : selects ? SELECTION_RESULT : REVEAL_RESULT;
    size_t result_count = moves ? 0 : selects ? 3 : 1;
    struct slice shown = calls_shown(name);
    const struct component_types *types = &self->types->components.at[self->components.active_component];
    size_t *at_index = slice_size_map_get(self->action_names, name);
    if (!at_index || *at_index >= types->actions.count)
        return command_then_refuse(shown, moves, selects, span, error);
    const struct types_ty_list *params = &types->actions.at[*at_index];
    if (params->count < result_count)
        return command_then_refuse(shown, moves, selects, span, error);
    uint32_t wants = params->count - result_count;
    for (size_t i = 0; i < result_count; i++) {
        if (!types_ty_equal(&params->at[wants + i], &result[i]))
            return command_then_refuse(shown, moves, selects, span, error);
    }
    if (wants != held.count)
        return command_then_refuse(shown, moves, selects, span, error);
    for (uint32_t i = 0; i < held.count; i++) {
        const struct expr *arg = &held.at[i];
        const struct types_ty *want = &params->at[i];
        struct types_ty given;
        if (!expr_compile(self, asm_, arg, scope, locals, &given, error))
            return false;
        if (!types_fits(want, &given, arg, scope, &self->types->shapes).some)
            return command_then_refuse(shown, moves, selects, span, error);
        tagged_enums_coerce_id(asm_, &given, want);
    }
    const struct plan *plan = plan_builder_plan(&self->b);
    struct slice target = plan_str(plan, plan_action(plan, self->actions.at[*at_index])->name);
    struct slice full = format("{}{}", prefix, target);
    return lower_lowerer_emit_command(self, asm_, action, full, held.count + (moves ? 1 : 0), span, error);
}

// The subject of a multi-arm `match`, pushed again by each arm that reads it.
struct lower_stmt_subject {
    const struct expr *subject;
    struct u16_option local;
};

static bool lower_stmt_subject_load(void *context, struct lower_lowerer *l, struct asm_ *asm_,
                                    const struct types_scope *scope, uint16_t *locals,
                                    struct lower_error *error) {
    const struct lower_stmt_subject *loader = context;
    return match_view_subject_loader(loader->subject, loader->local, l, asm_, scope, locals, error);
}

// stmts.rs:457-826
bool lower_lowerer_stmt(struct lower_lowerer *self, uint32_t action, struct asm_ *asm_,
                        const struct stmt *stmt, const struct types_scope *scope, uint16_t *locals,
                        struct lower_error *error) {
    const struct ast_component *root = self->root;
    struct types_ty ignored;
    switch (stmt->kind) {
    case STMT_LET:
        UNREACHABLE("bound by the block");
        break;
    case STMT_ASSIGN: {
        struct types_ty have;
        if (!expr_compile(self, asm_, &stmt->assign.expr, scope, locals, &have, error))
            return false;
        struct size_size_result *slot = slice_size_size_result_map_get(self->slot_names, stmt->assign.target);
        if (slot && slot->ok) {
            const struct component_types *component =
                &self->types->components.at[self->components.active_component];
            if (slot->value < component->slots.count)
                tagged_enums_coerce_id(asm_, &have, &component->slots.at[slot->value]);
        }
        if (self->sites) {
            if (sites_carries(TEXT("FocusEvent"), &have, &self->types->shapes))
                u32_set_add(&self->sites->focus_stores, action);
            PUSH(&self->sites->writes, ((struct u64_syntax_span_pair){
                                           .first = asm__position(asm_),
                                           .second = stmt->assign.span,
                                       }));
        }
        asm__store_slot(asm_, lower_lowerer_slot_named(self, stmt->assign.target));
        break;
    }
    case STMT_SEND: {
        const struct slice source = stmt->send.source;
        if (native_is_command(plan_builder_plan(&self->b), source)) {
            if (!native_check_command(plan_builder_plan(&self->b), self->reveal_view, source, stmt->send.args,
                                      stmt->send.span, error))
                return false;
        }
        bool activity = slice_in(source, "startActivity", "updateActivity", "endActivity");
        const struct types_ty_list *declared = slice_types_ty_list_map_get(self->source_params, source);
        bool shares = slice_equal(source, SHARE_SEND);
        struct expr_ref_list args = {};
        if (shares) {
            args = expr_command_args(source, stmt->send.args);
        } else {
            EACH (arg, stmt->send.args)
                PUSH(&args, arg);
        }
        if (shares && args.count > 3 && args.at[3] && args.at[3]->kind == EXPR_LIST) {
            if (!stmts_share_pictures(root->view, args.at[3]->list.items, error))
                return false;
        }
        struct slice_list types = {};
        for (uint32_t i = 0; i < args.count; i++) {
            const struct expr *arg = args.at[i];
            struct types_ty ty;
            if (!expr_compile_or_none(self, asm_, arg, scope, locals, &ty, error))
                return false;
            if (shares && arg)
                asm__simple(asm_, OPCODE_SOME);
            if (declared && i < declared->count)
                tagged_enums_coerce_id(asm_, &ty, &declared->at[i]);
            if (activity) {
                struct types_ty_option option = activities_option_type(source, i);
                if (option.some)
                    ty = option.value;
                uint32_t id;
                if (!lower_lowerer_ty_id(self, &ty, &id, error))
                    return false;
                PUSH(&types, format("{}", id));
            }
        }
        if (activity)
            asm__str(asm_, plan_builder_str(&self->b, slice_join(types, TEXT(","))));
        uint32_t m = self->mutations.at[*slice_size_map_get(self->mutation_names, stmt->send.target)];
        struct str_id source_id = plan_builder_str(&self->b, source);
        size_t count = args.count + (activity ? 1 : 0);
        const struct expr *key = stmt_send_key(stmt);
        if (key) {
            if (!expr_compile(self, asm_, key, scope, locals, &ignored, error))
                return false;
            asm__op(asm_, OPCODE_SEND_KEY,
                    LIST_OF(struct asm_arg_list, ((struct asm_arg){.kind = ASM_ARG_IDX, .idx = m})));
        }
        lower_lowerer_record_host_call(self, action, asm_, stmt->send.span);
        uint16_t n;
        if (!stmts_arguments(count, stmt->send.span, &n, error))
            return false;
        asm__send(asm_, m, source_id, n);
        break;
    }
    case STMT_REFRESH:
    case STMT_MORE:
    case STMT_RETRY: {
        const struct slice *target = stmt->kind == STMT_REFRESH ? &stmt->refresh.target
                                     : stmt->kind == STMT_MORE  ? &stmt->more.target
                                                                : &stmt->retry.target;
        size_t index = 0;
        EACH (r, root->resources) {
            if (slice_equal(r->name, *target))
                break;
            index++;
        }
        uint32_t r = self->resources.at[index];
        if (stmt->kind == STMT_RETRY && !root->resources.at[index].pages.some) {
            // Emit the ordinary if statement with an empty else arm.
            struct label done = asm__label(asm_);
            asm__failed_resource(asm_, r);
            asm__jump_if_false(asm_, done);
            asm__refresh(asm_, r);
            asm__jump(asm_, done);
            asm__place(asm_, done);
        } else {
            enum opcode op = stmt->kind == STMT_MORE    ? OPCODE_MORE_RESOURCE
                             : stmt->kind == STMT_RETRY ? OPCODE_RETRY_RESOURCE
                                                        : OPCODE_REFRESH;
            asm__op(asm_, op,
                    LIST_OF(struct asm_arg_list, ((struct asm_arg){.kind = ASM_ARG_IDX, .idx = r})));
        }
        break;
    }
    // A statically bound call expands to a block whose locals drop
    // before the next statement (LLP 1089 D8).
    case STMT_CALL:
        if (!lower_lowerer_block(self, action, asm_, stmt->call.body, scope, locals,
                                 (struct size_option){.some = true, .value = stmt->call.args.count}, error))
            return false;
        break;
    case STMT_IF: {
        struct types_ty cond;
        if (!expr_compile(self, asm_, &stmt->if_.cond, scope, locals, &cond, error))
            return false;
        struct label els = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__jump_if_false(asm_, els);
        if (!lower_lowerer_block(self, action, asm_, stmt->if_.then, scope, locals, (struct size_option){},
                                 error))
            return false;
        asm__jump(asm_, end);
        asm__place(asm_, els);
        if (!lower_lowerer_block(self, action, asm_, stmt->if_.otherwise, scope, locals,
                                 (struct size_option){}, error))
            return false;
        asm__place(asm_, end);
        break;
    }
    case STMT_MATCH: {
        struct types_ty subject;
        if (!expr_compile(self, asm_, &stmt->match.subject, scope, locals, &subject, error))
            return false;
        struct types_ty bound_ty =
            subject.kind == TYPES_TY_OPTION ? *subject.option : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        struct label is_none = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__jump_if_none(asm_, is_none);
        asm__simple(asm_, OPCODE_UNWRAP);
        asm__bind_local(asm_);
        uint16_t index;
        if (!error_next_local(locals, expr_span(&stmt->match.subject), &index, error))
            return false;
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push(&inner, LIST_OF(struct slice_ref_types_ty_triple_list,
                                         ((struct slice_ref_types_ty_triple){
                                             stmt->match.some.first,
                                             (struct ref){.kind = REF_LOCAL, .local = index}, bound_ty})));
        if (!lower_lowerer_block(self, action, asm_, stmt->match.some.second, &inner, locals,
                                 (struct size_option){}, error))
            return false;
        *locals -= 1;
        asm__drop_local(asm_);
        asm__jump(asm_, end);
        asm__place(asm_, is_none);
        asm__simple(asm_, OPCODE_POP);
        if (!lower_lowerer_block(self, action, asm_, stmt->match.none, scope, locals, (struct size_option){},
                                 error))
            return false;
        asm__place(asm_, end);
        break;
    }
    case STMT_MATCH_ARMS: {
        struct match_subject kind;
        if (!match_view_classify_subject(self, &stmt->match_arms.subject, stmt->match_arms.outcome, scope,
                                         stmt->match_arms.span, &kind, error))
            return false;
        struct u16_option subj_local = {};
        if (!stmt->match_arms.outcome) {
            struct types_ty subject;
            if (!expr_compile(self, asm_, &stmt->match_arms.subject, scope, locals, &subject, error))
                return false;
            asm__bind_local(asm_);
            uint16_t slot;
            if (!error_next_local(locals, expr_span(&stmt->match_arms.subject), &slot, error))
                return false;
            subj_local = (struct u16_option){.some = true, .value = slot};
        }
        struct lower_stmt_subject loader = {.subject = &stmt->match_arms.subject, .local = subj_local};
        struct label end = asm__label(asm_);
        uint32_t arm_count = stmt->match_arms.arms.count;
        for (uint32_t idx = 0; idx < arm_count; idx++) {
            const struct stmt_match_arm *arm = &stmt->match_arms.arms.at[idx];
            bool is_last = idx + 1 == arm_count;
            struct label next = asm__label(asm_);
            if (!is_last) {
                if (!match_view_emit_pattern_cond(self, asm_, &kind, &arm->pattern, scope, locals,
                                                  lower_stmt_subject_load, &loader, error))
                    return false;
                asm__jump_if_false(asm_, next);
            }
            struct slice_types_ty_arm_binding_source_triple_list bindings = {};
            if (!match_view_resolve_arm_bindings(self, &kind, &arm->pattern, arm->span, &bindings, error))
                return false;
            struct types_scope inner = types_scope_clone(scope);
            uint16_t bound_count = 0;
            struct slice_ref_types_ty_triple_list bound_entries = {};
            EACH (binding, bindings) {
                if (!match_view_emit_arm_binding_value(self, asm_, &binding->third, &binding->second, scope,
                                                       locals, lower_stmt_subject_load, &loader, error))
                    return false;
                asm__bind_local(asm_);
                uint16_t slot_idx;
                if (!error_next_local(locals, arm->span, &slot_idx, error))
                    return false;
                bound_count++;
                PUSH(&bound_entries, ((struct slice_ref_types_ty_triple){
                                         binding->first, (struct ref){.kind = REF_LOCAL, .local = slot_idx},
                                         binding->second}));
            }
            if (bound_entries.count)
                types_scope_push(&inner, bound_entries);
            if (!lower_lowerer_block(self, action, asm_, arm->body, &inner, locals, (struct size_option){},
                                     error))
                return false;
            for (uint16_t i = 0; i < bound_count; i++) {
                *locals -= 1;
                asm__drop_local(asm_);
            }
            if (!is_last) {
                asm__jump(asm_, end);
                asm__place(asm_, next);
            }
        }
        asm__place(asm_, end);
        if (subj_local.some) {
            *locals -= 1;
            asm__drop_local(asm_);
        }
        break;
    }
    case STMT_COMMAND: {
        const struct slice name = stmt->command.name;
        const struct expr_list args = stmt->command.args;
        const struct syntax_span span = stmt->command.span;
        if (self->origin && origin_state_has_write(self->origin, span)) {
            if (!lower_lowerer_origin_write(self, asm_, args, span, scope, *locals, false, error))
                return false;
            break;
        }
        if (slice_is(name, "observe") || slice_is(name, "observeAttributes")) {
            bool observe = slice_is(name, "observe");
            struct expr_list flat = {};
            const struct expr *record;
            if (observe) {
                struct expr severity =
                    args.count > 2
                        ? args.at[2]
                        : (struct expr){.kind = EXPR_STR, .str = {TEXT("info"), expr_span(&args.at[0])}};
                PUSH(&flat, args.at[0]);
                PUSH(&flat, severity);
                record = args.count > 1 ? &args.at[1] : NULL;
            } else {
                record = args.count ? &args.at[0] : NULL;
            }
            if (record && record->kind == EXPR_CALL) {
                EACH (field, record->call.args) {
                    if (field->kind == EXPR_NAMED_ARG) {
                        PUSH(&flat, ((struct expr){.kind = EXPR_STR,
                                                   .str = {field->named_arg.name, field->named_arg.span}}));
                        PUSH(&flat, *field->named_arg.value);
                    }
                }
            }
            for (uint32_t i = 0; i < flat.count; i++) {
                if (!expr_compile_or_none(self, asm_, &flat.at[i], scope, locals, &ignored, error))
                    return false;
            }
            if (!lower_lowerer_emit_command(self, asm_, action, name, flat.count, span, error))
                return false;
            break;
        }
        if (slice_in(name, "showPane", "hidePane")) {
            uint32_t slot;
            if (!lower_lowerer_pane_slot(self, name, &args.at[0], span, &slot, error))
                return false;
            asm__bool(asm_, slice_is(name, "hidePane"));
            asm__store_slot(asm_, slot);
            break;
        }
        if (slice_is(name, "sendGameMessage")) {
            if (args.count < 3)
                return error_err(TEXT("lower-game-message"), TEXT("name a surface, topic and payload"), span,
                                 error);
            struct types_ty ty;
            if (!expr_compile(self, asm_, &args.at[0], scope, locals, &ty, error))
                return false;
            if (!expr_compile(self, asm_, &args.at[1], scope, locals, &ty, error))
                return false;
            if (!expr_compile(self, asm_, &args.at[2], scope, locals, &ty, error))
                return false;
            uint32_t payload_type;
            if (!lower_lowerer_ty_id(self, &ty, &payload_type, error))
                return false;
            asm__number(asm_, payload_type);
            size_t rest = args.count - 3;
            if (rest == 1) {
                struct types_ty id;
                if (!expr_compile(self, asm_, &args.at[3], scope, locals, &id, error))
                    return false;
                if (id.kind != TYPES_TY_STRING)
                    return error_err(TEXT("lower-game-message"),
                                     TEXT("sendGameMessage request ID must be a string"), span, error);
            }
            asm__command(asm_, plan_builder_str(&self->b, name), rest == 0 ? 4 : 5);
            break;
        }
        // Said beside the rest, not in their place: a design's own
        // refusal (an axis declared twice) comes first.
        if (slice_is(name, "setMode")) {
            struct lower_error refusal;
            if (!theme_set_mode_args(&self->cx, args, span, &refusal))
                lower_lowerer_own_push(self, refusal);
        }
        if (!frames_check_command(root->view, name, args, error))
            return false;
        if (slice_starts(name, TEXT("@local/"))) {
            if (!native_check_command(plan_builder_plan(&self->b), self->reveal_view, name, args, span,
                                      error))
                return false;
        }
        bool iframe = slice_is(name, "postMessage")
                      && !(args.count > 1 && args.at[1].kind == EXPR_STR
                           && slice_set_has(self->canvas_targets, args.at[1].str.text));
        struct slice_expr_list_syntax_span_triple_option then = expr_command_then(args);
        struct expr_ref_list call_args = expr_command_args(name, args);
        const struct expr *files = NULL;
        if (slice_is(name, "share") && call_args.count >= 4)
            files = call_args.at[3];
        if (files && files->kind == EXPR_LIST) {
            if (!stmts_share_pictures(root->view, files->list.items, error))
                return false;
        }
        if (slice_is(name, "scrollIntoView")) {
            if (!collection_check_reveal(self->reveal_view, call_args, error))
                return false;
        }
        for (uint32_t i = 0; i < call_args.count; i++) {
            if (!expr_compile_or_none(self, asm_, call_args.at[i], scope, locals, &ignored, error))
                return false;
        }
        // An absent iframe must drop, never enter the canvas's pending queue.
        if (iframe) {
            struct expr iframe_arg = {.kind = EXPR_STR, .str = {TEXT("iframe"), span}};
            if (!expr_compile_or_none(self, asm_, &iframe_arg, scope, locals, &ignored, error))
                return false;
        }
        if (files && self->sites) {
            struct u32_size_pair call = {.first = action, .second = asm__position(asm_)};
            struct syntax_span_syntax_span_list_pair found = {.first = expr_span(files),
                                                              .second = stmts_share_paths(files)};
            u32_size_pair_syntax_span_syntax_span_list_pair_map_put(&self->sites->share_files, call, found);
        }
        // A motion and its action are one command, with the element's `id` first.
        if (!slice_is(name, "motion") || !then.some) {
            size_t argc = call_args.count + (iframe ? 1 : 0);
            if (!lower_lowerer_emit_command(self, asm_, action, name, argc, span, error))
                return false;
        }
        if (then.some) {
            if (!lower_lowerer_command_then(self, name, action, asm_, then.value, scope, locals, error))
                return false;
        }
        break;
    }
    }
    return true;
}

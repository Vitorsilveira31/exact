// contract/lower/src/expr.rs
#include "lower.h"

struct composite_key_context {
    struct lower_lowerer *l;
    const struct types_scope *scope;
    uint16_t *locals;
    const struct expr *fields[2];
};

static bool composite_key_part(void *context, struct asm_ *asm_, size_t part, bool *out,
                               struct lower_error *error) {
    struct composite_key_context *c = context;
    struct types_ty t;
    TRY(expr_compile(c->l, asm_, c->fields[part], c->scope, c->locals, &t, error));
    *out = t.kind == TYPES_TY_STRING;
    return true;
}

// `as u32` from a double: NaN and negatives give 0, large values saturate.
static uint32_t saturating_u32(double value) {
    if (!(value >= 0))
        return 0;
    if (value >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)value;
}

static struct types_ty types_option_of(struct types_ty item) {
    return (struct types_ty){.kind = TYPES_TY_OPTION, .option = BOX(item)};
}

static struct types_ty failure_option(void) {
    return types_option_of((struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("Failure")});
}

static struct asm_ *asm_index_op(struct asm_ *asm_, enum opcode op, uint32_t index) {
    return asm__op(asm_, op,
                   LIST_OF(struct asm_arg_list, (struct asm_arg){.kind = ASM_ARG_IDX, .idx = index}));
}

// expr.rs:594-987
bool expr_compile_call(struct lower_lowerer *l, struct asm_ *asm_, struct slice name, struct expr_list args,
                       struct syntax_span span, struct value_scope ValueScope, struct types_ty *out,
                       struct lower_error *error) {
    const struct types_scope *scope = ValueScope.first;
    uint16_t *locals = ValueScope.second;
    bool motion = ValueScope.third;
    struct types_ty t;

    if (slice_equal(name, ARRAY_FROM_LENGTH) && args.count == 1) {
        TRY(expr_compile(l, asm_, &args.at[0], scope, locals, &t, error));
        plan_builder_count_scalars(&l->b, asm_);
        *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
        return true;
    }
    if (slice_equal(name, LOCAL_ID_KEY) && args.count == 1) {
        TRY(expr_compile(l, asm_, &args.at[0], scope, locals, &t, error));
        if (t.kind != TYPES_TY_STRING)
            asm__call(asm_, STDLIB_TO_STRING);
        // Keep authored keys containing ':' or '%' inside their own segment.
        asm__call(asm_, STDLIB_ENCODE_URI_COMPONENT);
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    if (slice_equal(name, LIST_ACTIONS_PENDING) && args.count == 1 && args.at[0].kind == EXPR_NUMBER) {
        lower_lowerer_mutation_read(l, asm_, saturating_u32(args.at[0].number.value),
                                    OPCODE_PENDING_MUTATION);
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    if (slice_equal(name, GRIP_NAME) && args.count == 2) {
        const struct expr *label = &args.at[0];
        const struct expr *fallback = &args.at[1];
        TRY(expr_compile(l, asm_, label, scope, locals, &t, error));
        if (!types_ty_is_string(&t))
            return error_err(
                TEXT("lower-attr-type"),
                TEXT("Give the grip a string `aria-label` or omit it to name the row by its key."), span,
                error);
        struct label blank = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__bind_local(asm_);
        uint16_t written;
        TRY(error_next_local(locals, span, &written, error));
        asm__load_local(asm_, written);
        asm__call(asm_, STDLIB_TRIM);
        asm__str(asm_, plan_builder_str(&l->b, TEXT("")));
        asm__simple(asm_, OPCODE_NE);
        asm__jump_if_false(asm_, blank);
        asm__load_local(asm_, written);
        asm__jump(asm_, end);
        asm__place(asm_, blank);
        TRY(expr_compile(l, asm_, fallback, scope, locals, &t, error));
        asm__place(asm_, end);
        asm__drop_local(asm_);
        *locals -= 1;
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    if (slice_equal(name, COMPOSITE_KEY) && args.count == 2) {
        struct str_id colon = plan_builder_str(&l->b, TEXT(":"));
        struct composite_key_context c = {l, scope, locals, {&args.at[0], &args.at[1]}};
        TRY(collection_composite_key_lower_error(asm_, colon, composite_key_part, &c, error));
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    if (slice_is(name, "formatId") && !slice_fn_decl_ref_expr_ref_pair_map_has(l->fns, name))
        return tagged_enums_compile_format_id(l, asm_, args, span, scope, locals, out, error);
    if (slice_is(name, "splitCollapsed") && !slice_fn_decl_ref_expr_ref_pair_map_has(l->fns, name)) {
        if (!(args.count == 2 && args.at[1].kind == EXPR_STR))
            return error_err(TEXT("type-argument"), TEXT("splitCollapsed needs a literal split name"), span,
                             error);
        struct slice route = args.at[1].str.text;
        // Share a synchronous source across components and visits. The reader is
        // qualified by its record shape even when a host loads a plan directly.
        const size_t *found = slice_size_map_get(l->types->shapes.route_splits, route);
        if (!found)
            return error_err(TEXT("type-argument"), TEXT("splitCollapsed needs a declared split"), span,
                             error);
        size_t index = *found;
        if (l->sites && !l->sites->split_read.some)
            l->sites->split_read = (struct syntax_span_option){true, span};
        struct slice resource_name = format("{}:{}", PLAN_SPLIT_READ, index);
        const struct plan *plan = plan_builder_plan(&l->b);
        uint32_t id = 0;
        bool existing = false;
        for (uint32_t i = 0; i < plan->resources.count && !existing; i++) {
            if (slice_equal(plan_str(plan, plan->resources.at[i].name), resource_name)) {
                existing = true;
                id = i;
            }
        }
        if (!existing) {
            bool has_source = false;
            for (uint32_t i = 0; i < plan->sources.count && !has_source; i++)
                has_source = slice_equal(plan_str(plan, plan->sources.at[i].name), TEXT("exactViewport"));
            struct types_ty bool_ty = {.kind = TYPES_TY_BOOL};
            uint32_t boolean;
            TRY(lower_lowerer_ty_id(l, &bool_ty, &boolean, error));
            struct slice_u32_pair_list fields = {};
            PUSH(&fields, ((struct slice_u32_pair){format("{}", index), boolean}));
            uint32_t ty = plan_builder_record(&l->b, PLAN_SPLIT_READ, fields);
            if (!has_source)
                plan_builder_source(&l->b, TEXT("exactViewport"), (struct u32_list){}, ty);
            id = plan_builder_resource(&l->b, resource_name, TEXT("exactViewport"), (struct plan_code_list){},
                                       ty, nullptr);
        }
        asm__load_resource(asm_, id);
        asm__field(asm_, 0);
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    if (slice_is(name, "paneHidden") && !slice_fn_decl_ref_expr_ref_pair_map_has(l->fns, name)
        && args.count == 2) {
        uint32_t slot;
        TRY(lower_lowerer_pane_slot(l, name, &args.at[1], span, &slot, error));
        asm__load_slot(asm_, slot);
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    if (slice_is(name, "path") && !slice_fn_decl_ref_expr_ref_pair_map_has(l->fns, name))
        return lower_lowerer_compile_path(l, asm_, args, span, scope, locals, out, error);
    if (strings_is_text_call(name, span, scope, &l->types->shapes))
        return lower_lowerer_text_call(l, asm_, args, span, scope, locals, out, error);
    struct types_ty_option origin = lower_lowerer_origin_status(l, asm_, name, args, scope);
    if (origin.some) {
        *out = origin.value;
        return true;
    }
    if (slice_is(name, "failed") || slice_is(name, "failure")) {
        bool failed = slice_is(name, "failed");
        if (!(args.count == 1 && args.at[0].kind == EXPR_IDENT))
            return error_err(TEXT("lower-failed"), format("`{}(x)` names one resource", name), span, error);
        struct slice target = args.at[0].ident.name;
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
        if (found.some && found.value.first.kind == REF_RESOURCE) {
            uint32_t r = l->resources.at[found.value.first.resource];
            if (failed)
                asm__failed_resource(asm_, r);
            else
                asm__failure_resource(asm_, r);
        } else if (found.some && found.value.first.kind == REF_MUTATION) {
            uint32_t m = l->mutations.at[found.value.first.mutation];
            lower_lowerer_mutation_read(l, asm_, m,
                                        failed ? OPCODE_FAILED_MUTATION : OPCODE_FAILURE_MUTATION);
        } else {
            return error_err(TEXT("lower-failed"), format("`{}` is not a resource or mutation", target), span,
                             error);
        }
        if (failed) {
            *out = (struct types_ty){.kind = TYPES_TY_BOOL};
            return true;
        }
        *out = failure_option();
        return true;
    }
    struct opcode_option page = pages_page_status(name);
    if (page.some) {
        if (!(args.count == 1 && args.at[0].kind == EXPR_IDENT))
            return error_err(TEXT("lower-pages-status"), TEXT("name one paginated resource"), span, error);
        struct slice target = args.at[0].ident.name;
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
        if (!(found.some && found.value.first.kind == REF_RESOURCE))
            return error_err(TEXT("lower-pages-status"), TEXT("name a paginated resource"), span, error);
        asm_index_op(asm_, page.value, l->resources.at[found.value.first.resource]);
        *out = page.value == OPCODE_FAILURE_MORE_RESOURCE ? failure_option()
                                                          : (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    if (slice_is(name, "current")) {
        // Typed already: one name, a resource (LLP 1161.001 D2).
        if (!(args.count == 1 && args.at[0].kind == EXPR_IDENT))
            return error_err(TEXT("lower-current"), TEXT("`current(x)` names one resource"), span, error);
        struct slice target = args.at[0].ident.name;
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
        if (!(found.some && found.value.first.kind == REF_RESOURCE))
            return error_err(TEXT("lower-current"), format("`{}` is not a resource", target), span, error);
        asm__current_resource(asm_, l->resources.at[found.value.first.resource]);
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    if (slice_is(name, "pending")) {
        if (!(args.count >= 1 && args.at[0].kind == EXPR_IDENT))
            return error_err(TEXT("lower-pending"), TEXT("`pending(x)` names one resource or mutation"), span,
                             error);
        struct slice target = args.at[0].ident.name;
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
        if (found.some && found.value.first.kind == REF_RESOURCE) {
            asm__pending_resource(asm_, l->resources.at[found.value.first.resource]);
        } else if (found.some && found.value.first.kind == REF_MUTATION) {
            uint32_t i = found.value.first.mutation;
            uint32_t mutation = l->mutations.at[i];
            if (args.count >= 2) {
                struct u32_x2_option owned = plan_mutation_status(plan_builder_plan(&l->b), i);
                if (owned.some)
                    asm__load_slot(asm_, owned.value.at[0]);
                TRY(expr_compile(l, asm_, &args.at[1], scope, locals, &t, error));
                if (owned.some)
                    asm__call(asm_, STDLIB_INCLUDES);
                else
                    asm_index_op(asm_, OPCODE_PENDING_KEY, mutation);
            } else {
                lower_lowerer_mutation_read(l, asm_, mutation, OPCODE_PENDING_MUTATION);
            }
        } else {
            return error_err(TEXT("lower-pending"), format("`{}` is not a resource or a mutation", target),
                             span, error);
        }
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    if (records_builds_record(name, args, span, scope, &l->types->shapes))
        return records_record(l, asm_, name, args, scope, locals, out, error);
    if (slice_equal(name, BUILTIN_SOME) && args.count == 1) {
        struct types_ty held;
        TRY(expr_compile(l, asm_, &args.at[0], scope, locals, &held, error));
        if (held.kind == TYPES_TY_OPTION) {
            *out = held;
            return true;
        }
        asm__simple(asm_, OPCODE_SOME);
        *out = types_option_of(held);
        return true;
    }
    const struct fn_decl_ref_expr_ref_pair *fn = slice_fn_decl_ref_expr_ref_pair_map_get(l->fns, name);
    if (fn) {
        const struct fn_decl *f = fn->first;
        const struct expr *shared = fn->second;
        bool share = !motion && slice_u32_u32_pair_option_map_has(l->fn_budget.shared, name);
        uint16_t base = *locals;
        const struct types_ty_list_types_ty_pair *shape =
            slice_types_ty_list_types_ty_pair_map_get(l->types->shapes.fns, name);
        const struct types_ty_list param_tys = shape->first;
        struct slice_ref_types_ty_triple_list params = {};
        for (uint32_t i = 0; i < f->params.count && i < args.count && i < param_tys.count; i++) {
            const struct syntax_ast_param *param = &f->params.at[i];
            const struct expr *arg = &args.at[i];
            const struct types_ty *want = &param_tys.at[i];
            if (share) {
                struct types_ty have;
                TRY(expr_compile(l, asm_, arg, scope, locals, &have, error));
                tagged_enums_coerce_id(asm_, &have, want);
            } else {
                struct ref local;
                TRY(expr_argument_local(l, asm_, arg, want, scope, locals, &local, error));
                PUSH(&params, ((struct slice_ref_types_ty_triple){param->name, local, types_ty_clone(want)}));
            }
        }
        TRY(fn_budget_enter(&l->fn_budget, name, span, error));
        bool body_ok;
        if (share) {
            struct types_ty ignored;
            body_ok = functions_call(l, asm_, f, span, &ignored, error);
        } else {
            // Inline bodies see only their own parameters (LLP 1017 P5).
            struct opcode_u16_type_kind_triple_list read = {};
            EACH (p, params)
                PUSH(&read, functions_read_at(p->second, &p->third));
            struct asm_expansion note = {
                .start = asm__position(asm_),
                .locals = *locals,
                .params = read,
                .result = functions_kind(&shape->second),
            };
            struct types_scope inner = types_scope_default();
            types_scope_push(&inner, params);
            struct types_ty ignored;
            body_ok = expr_compile_value(l, asm_, shared, &inner, locals, motion, &ignored, error);
            note.end = asm__position(asm_);
            PUSH(&asm_->expansions, note);
        }
        POP(&l->fn_budget.chain);
        if (!body_ok)
            return false;
        while (*locals > base) {
            *locals -= 1;
            asm__drop_local(asm_);
        }
        *out = types_ty_clone(&shape->second);
        return true;
    }
    struct stdlib_option op = calls_resolve_stdlib(name);
    if (op.some && (op.value == STDLIB_MAP || op.value == STDLIB_FILTER) && args.count == 2)
        return expr_callback_call(l, asm_, op.value, &args.at[0], &args.at[1], scope, locals, out, error);
    if (op.some && op.value == STDLIB_SORT_BY && args.count >= 2)
        return expr_sort_by(l, asm_, &args.at[0], &args.at[1], SUBLIST(args, 2, args.count), scope, locals,
                            out, error);
    if (!op.some)
        return error_err(TEXT("lower-unknown-function"), format("`{}` is not in the stdlib roster", name),
                         span, error);
    enum stdlib f = op.value;
    // `x.length` of a record reads its `length` field, as the checker
    // resolved it (contract_types `infer_length`).
    if (f == STDLIB_LENGTH && args.count == 1) {
        struct types_ty obj;
        TRY(expr_compile(l, asm_, &args.at[0], scope, locals, &obj, error));
        if (obj.kind == TYPES_TY_RECORD) {
            struct size_types_ty_ref_pair_option field =
                types_shapes_field(&l->types->shapes, obj.record, TEXT("length"));
            if (!field.some)
                return error_err(TEXT("lower-unknown-field"),
                                 format("`{}` has no field `length`", obj.record), span, error);
            uint16_t operand;
            TRY(records_field_operand(field.value.first, TEXT("length"), span, &operand, error));
            asm__field(asm_, operand);
            *out = types_ty_clone(field.value.second);
            return true;
        }
        asm__call(asm_, f);
        *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
        return true;
    }
    if (f == STDLIB_FORMAT_SHORTCUT && args.count == 1 && args.at[0].kind == EXPR_STR
        && l->cx.shortcut_platform.some && !slice_is(l->cx.shortcut_platform.value, "web")) {
        struct slice host = l->cx.shortcut_platform.value;
        asm__str(asm_, plan_builder_str(&l->b, shortcut_label(args.at[0].str.text, host)));
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    uint16_t base = *locals;
    struct types_ty_list given = {};
    size_t zoned;
    TRY(formats_zoned(l, asm_, f, args, scope, locals, &zoned, error));
    for (size_t i = zoned; i < args.count; i++) {
        TRY(expr_compile(l, asm_, &args.at[i], scope, locals, &t, error));
        PUSH(&given, t);
    }
    // The defaults of trailing optional parameters the call omitted
    // (LLP 1088 D2): the plan's call always carries the full arity.
    struct stdlib_default_list defaults = stdlib_omitted(f, args.count);
    EACH (d, defaults) {
        if (d->kind == STDLIB_DEFAULT_NUMBER)
            asm__number(asm_, d->number);
        else
            asm__str(asm_, plan_builder_str(&l->b, d->str));
    }
    if (f == STDLIB_UTC_OFFSET_AT || f == STDLIB_TIMESTAMP_AT)
        formats_time_zones(&l->b, &args.at[stdlib_arity(f) - 1]);
    if (stdlib_platform(f)) {
        bool web = l->cx.shortcut_platform.some && slice_is(l->cx.shortcut_platform.value, "web");
        bool none = !l->cx.shortcut_platform.some;
        // `None` in the Rust match: the keyboard resource, not a platform name.
        bool keyboard = web && !l->cx.hostless;
        struct slice platform = HOST_PLATFORM;
        if ((web || none) && l->cx.hostless)
            platform = HOSTLESS_KEYBOARD;
        else if (!none)
            platform = l->cx.shortcut_platform.value;
        if (keyboard) {
            uint32_t res;
            TRY(lower_lowerer_keyboard(l, &res, error));
            asm__load_resource(asm_, res);
            asm__field(asm_, 0);
        } else {
            asm__str(asm_, plan_builder_str(&l->b, platform));
        }
    }
    if (stdlib_paged(f))
        TRY(lower_lowerer_push_page_language(l, asm_, error));
    if (stdlib_localized(f)) {
        if (f == STDLIB_FORMAT_DATE && args.count > 2 && args.at[2].kind == EXPR_STR)
            used_fields_select(&l->format_fields, args.at[2].str.text);
        l->format_fields.ranges = l->format_fields.ranges || f == STDLIB_FORMAT_DATE_RANGE;
        l->format_fields.durations = l->format_fields.durations || f == STDLIB_FORMAT_DURATION;
        l->format_fields.relative_times = l->format_fields.relative_times || f == STDLIB_RELATIVE_TIME;
        l->format_fields.file_sizes =
            l->format_fields.file_sizes
            || (f == STDLIB_FORMAT_NUMBER && args.count > 1 && args.at[1].kind == EXPR_STR
                && slice_is(args.at[1].str.text, "file"));
        TRY(lower_lowerer_push_format_locale(l, asm_, error));
    }
    if (f == STDLIB_GRAPHEMES) {
        // The plan's check of the call reads this row.
        struct types_ty returns = types_ty_from_roster(stdlib_returns(f));
        uint32_t row;
        TRY(lower_lowerer_ty_id(l, &returns, &row, error));
    }
    asm__call(asm_, f);
    while (*locals > base) {
        *locals -= 1;
        asm__drop_local(asm_);
    }
    const struct types_ty *first = given.count > 0 ? &given.at[0] : nullptr;
    const struct types_ty *second = given.count > 1 ? &given.at[1] : nullptr;
    // `first(T[])` is `option<T>` (LLP 1054.000 C4).
    if ((f == STDLIB_FIRST || f == STDLIB_AT) && first
        && (first->kind == TYPES_TY_LIST || first->kind == TYPES_TY_BOUNDED_LIST)) {
        const struct types_ty *item = first->kind == TYPES_TY_LIST ? first->list : first->bounded_list.item;
        *out = types_option_of(types_ty_clone(item));
        return true;
    }
    // A list's own type, or text's (LLP 1088 §9.1).
    if (f == STDLIB_CONCAT && first && second) {
        *out = expr_concat_type(first, second, types_shapes_tracks_list_maxima(&l->types->shapes));
        return true;
    }
    if (f == STDLIB_SLICE && first && first->kind == TYPES_TY_ENUM) {
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    if (f == STDLIB_SLICE && first
        && (first->kind == TYPES_TY_STRING || first->kind == TYPES_TY_LIST
            || first->kind == TYPES_TY_BOUNDED_LIST)) {
        *out = types_ty_clone(first);
        return true;
    }
    if (f == STDLIB_FLAT && first) {
        struct types_ty_option flat = types_ty_flattened(first);
        *out = flat.some ? flat.value : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        return true;
    }
    if (f == STDLIB_CONCAT || f == STDLIB_SLICE || f == STDLIB_FLAT) {
        *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        return true;
    }
    *out = types_ty_from_roster(stdlib_returns(f));
    return true;
}

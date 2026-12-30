// contract/types/src/inference.rs
#include "types.h"

static bool inference_infer_unbounded(const struct expr *e, const struct types_scope *scope,
                                      const struct types_shapes *shapes, struct types_ty *out,
                                      struct type_error *error);

// inference.rs:12-16
bool inference_infer(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes,
                     struct types_ty *out, struct type_error *error) {
    struct types_ty t;
    TRY(inference_infer_unbounded(e, scope, shapes, &t, error));
    TRY(types_shapes_bounded(shapes, &t, expr_span(e), error));
    *out = t;
    return true;
}

struct list_item_context {
    const struct types_scope *scope;
    const struct types_shapes *shapes;
};

static bool list_item_infer(void *context, size_t, const struct expr *item, struct types_ty *out,
                            struct type_error *error) {
    const struct list_item_context *c = context;
    return inference_infer(item, c->scope, c->shapes, out, error);
}

// inference.rs:18-334
static bool inference_infer_unbounded(const struct expr *e, const struct types_scope *scope,
                                      const struct types_shapes *shapes, struct types_ty *out,
                                      struct type_error *error) {
    switch (e->kind) {
    case EXPR_NUMBER:
        *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
        return true;
    case EXPR_STR: {
        struct types_ty *defaulted = syntax_span_types_ty_map_get(shapes->defaulted_inputs, e->str.span);
        *out = defaulted ? types_ty_clone(defaulted) : (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    case EXPR_BOOL:
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    case EXPR_TEMPLATE:
        EACH (p, e->template.parts) {
            if (p->kind != TEMPLATE_PART_EXPR)
                continue;
            struct types_ty t;
            TRY(inference_infer(&p->expr, scope, shapes, &t, error));
            if (t.kind != TYPES_TY_NUMBER && t.kind != TYPES_TY_STRING && t.kind != TYPES_TY_ENUM
                && t.kind != TYPES_TY_BOOL) {
                const char *hint =
                    t.kind == TYPES_TY_ID ? ": format an opaque `Id<T>` explicitly with `formatId(...)`" : "";
                return sink_err_for_type(
                    &t, TEXT("type-template-part"),
                    format("a template part must be a number, string, or bool, not `{}`{}", types_ty_text(&t),
                           hint),
                    expr_span(&p->expr), error);
            }
        }
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    case EXPR_NONE:
        *out = (struct types_ty){.kind = TYPES_TY_OPTION,
                                 .option = BOX((struct types_ty){.kind = TYPES_TY_UNKNOWN})};
        return true;
    // `[a, b]`'s items unify as the arms of `?:` do (LLP 1088 §9.1).
    // `[]` is a `list<?>` as `none` is an `option<?>`: the other arm of a
    // `match` or `?:`, a declared `list<T>`, or a write into the state
    // it initializes fills the `?` through `unify`.
    case EXPR_LIST: {
        struct list_item_context context = {scope, shapes};
        struct types_ty item;
        TRY(lists_literal(e->list.items, list_item_infer, &context, &item, error));
        if (shapes->track_list_maxima)
            *out = (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST,
                                     .bounded_list = {BOX(item), e->list.items.count}};
        else
            *out = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(item)};
        return true;
    }
    case EXPR_SOME:
        return optional_chain_some(e->some.value, scope, shapes, out, error);
    case EXPR_NAMED_ARG:
        return sink_err(
            TEXT("type-named-argument"),
            TEXT("named arguments go to a component use, a shape's call (`Row(title=…)`), `empty(…)`, "
                 "`t(…)`, a canvas `surface=` binding and `share`, `scrollIntoView`, "
                 "`setSelectionRange`; another call's arguments are positional"),
            e->named_arg.span, error);
    case EXPR_HOLE:
        *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        return true;
    case EXPR_OUTCOME_IS: {
        struct types_ty t;
        TRY(inference_infer(e->outcome_is.subject, scope, shapes, &t, error));
        if (t.kind == TYPES_TY_UNKNOWN) {
            *out = (struct types_ty){.kind = TYPES_TY_BOOL};
            return true;
        }
        return sink_err(
            TEXT("type-outcome-subject"),
            format("`is Ok|Pending|Failed|Idle` requires an unshadowed `resource` or `mutation`, given `{}`",
                   types_ty_text(&t)),
            e->outcome_is.span, error);
    }
    case EXPR_IDENT: {
        struct slice name = e->ident.name;
        struct syntax_span span = e->ident.span;
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
        if (found.some) {
            if (shapes->collections && syntax_span_set_has(shapes->collections->reads, span))
                return sink_err(
                    TEXT("type-collection-window"),
                    format("rename the value shadowing `{}` to read that collection in one windowed list",
                           name),
                    span, error);
            *out = types_ty_clone(found.value.second);
            return true;
        }
        const struct types_ty_u8_list_pair *data = types_shapes_data(shapes, name);
        if (data) {
            *out = types_ty_clone(&data->first);
            return true;
        }
        if (shapes->collections) {
            const struct collections *collections = shapes->collections;
            const struct collection_decl *decl = collections_collection(collections, name, span);
            if (decl) {
                if (syntax_span_set_has(collections->reads, span)) {
                    struct types_ty record = {.kind = TYPES_TY_RECORD, .record = decl->shape};
                    *out = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(record)};
                    return true;
                }
                *error = collections_window_error(name, span);
                return false;
            }
            struct status_ref_option status = collections_status(collections, name, span);
            if (status.some && status.value.kind == STATUS_REF_WRITE)
                return sink_err(TEXT("type-write-result-value"),
                                format("read `{}` with `pending({})`, `failed({})` or `failure({})`", name,
                                       name, name, name),
                                span, error);
        }
        struct slice hint;
        if (scope->probing) {
            hint = TEXT("");
        } else if (slice_contains(name, TEXT("-"))) {
            hint = TEXT(
                " (a name may contain hyphens, as in CSS, so subtraction between two names needs spaces: "
                "`a - b`)");
        } else {
            struct slice_option guess = types_scope_suggest(scope, name);
            hint = guess.some ? format("; did you mean `{}`?", guess.value) : TEXT("");
        }
        return sink_err_dependent(slice_is(name, "?"), TEXT("type-unknown-name"),
                                  format("unknown name `{}`{}", name, hint), span, error);
    }
    case EXPR_MEMBER: {
        struct syntax_span_option site = types_shapes_write_id_site(shapes, e);
        if (site.some) {
            if (types_scope_write_id(scope, site.value).some) {
                *out = (struct types_ty){.kind = TYPES_TY_STRING};
                return true;
            }
            return sink_err(
                TEXT("type-write-result-value"),
                TEXT("read a write result's `id` after a named origin `add` in the same action block"),
                expr_span(e->member.base), error);
        }
        struct types_ty t;
        TRY(inference_infer(e->member.base, scope, shapes, &t, error));
        if (expr_in_optional_chain(e->member.base))
            return optional_chain_field(&t, e->member.field, e->member.span, scope, shapes, out, error);
        switch (t.kind) {
        case TYPES_TY_RECORD: {
            struct size_types_ty_ref_pair_option found =
                types_shapes_field(shapes, t.record, e->member.field);
            if (found.some) {
                *out = types_ty_clone(found.value.second);
                return true;
            }
            *error = types_shapes_unknown_field(shapes, t.record, e->member.field, e->member.span, scope);
            return false;
        }
        case TYPES_TY_OPTION:
            *error = checks_option_field_error(&t, t.option, e->member.field, shapes, e->member.span);
            return false;
        default: {
            // `xs.length`, `xs.map`: the web's properties and methods.
            struct slice field = e->member.field;
            struct slice fix = TEXT("");
            if (slice_in(field, "length", "map", "filter", "join", "includes", "startsWith", "endsWith",
                         "concat", "slice", "indexOf", "split", "count", "size"))
                fix = format(": {}", idioms_method_fix(field));
            return sink_err_for_type(&t, TEXT("type-not-a-record"),
                                     format("`{}` has no fields{}", types_ty_text(&t), fix), e->member.span,
                                     error);
        }
        }
    }
    case EXPR_CALL:
        return calls_infer_call(e->call.name, e->call.args, e->call.span, scope, shapes, out, error);
    case EXPR_RECORD_UPDATE:
        return records_infer_record_update(e->record_update.base, e->record_update.fields,
                                           e->record_update.span, scope, shapes, out, error);
    case EXPR_UNARY: {
        struct type_error_option refused =
            calls_unquoted_token(e->unary.op, e->unary.operand, scope, e->unary.span);
        if (refused.some) {
            *error = refused.value;
            return false;
        }
        struct types_ty t;
        TRY(inference_infer(e->unary.operand, scope, shapes, &t, error));
        if (t.kind == TYPES_TY_UNKNOWN) {
            *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
            return true;
        }
        bool negate = e->unary.op == UN_OP_NEG;
        const char *sign = negate ? "-" : "!";
        enum types_ty_kind takes = negate ? TYPES_TY_NUMBER : TYPES_TY_BOOL;
        if (t.kind != takes)
            return sink_err(TEXT("type-operand"),
                            format("cannot apply `{}` to `{}`", sign, types_ty_text(&t)), e->unary.span,
                            error);
        *out = t;
        return true;
    }
    case EXPR_BINARY: {
        enum bin_op op = e->binary.op;
        const struct expr *a = e->binary.left;
        const struct expr *b = e->binary.right;
        struct syntax_span span = e->binary.span;
        bool equality = op == BIN_OP_EQ || op == BIN_OP_NE;
        struct types_ty ta, tb;
        // `==` and `!=` judge a string literal against an enum operand.
        if (equality) {
            TRY(enums_operand(a, b, scope, shapes, &ta, error));
            TRY(enums_operand(b, a, scope, shapes, &tb, error));
            TRY(held_compared(&ta, &tb, span, error));
        } else {
            TRY(inference_infer(a, scope, shapes, &ta, error));
            TRY(inference_infer(b, scope, shapes, &tb, error));
        }
        // An operand still `?` (a derive not yet settled in the fixpoint)
        // defers the whole expression; the fixpoint retries it.
        if (ta.kind == TYPES_TY_UNKNOWN || tb.kind == TYPES_TY_UNKNOWN) {
            bool arithmetic = op == BIN_OP_ADD || op == BIN_OP_SUB || op == BIN_OP_MUL || op == BIN_OP_DIV
                              || op == BIN_OP_REM;
            *out = (struct types_ty){.kind = arithmetic ? TYPES_TY_UNKNOWN : TYPES_TY_BOOL};
            return true;
        }
        bool a_string = types_ty_is_string(&ta), b_string = types_ty_is_string(&tb);
        bool a_number = ta.kind == TYPES_TY_NUMBER, b_number = tb.kind == TYPES_TY_NUMBER;
        switch (op) {
        case BIN_OP_ADD: {
            if (a_number && b_number) {
                *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
                return true;
            }
            if (a_string && b_string) {
                *out = (struct types_ty){.kind = TYPES_TY_STRING};
                return true;
            }
            // @ref LLP 1116.016 D5 — `"Total: " + n` is a template.
            bool a_scalar = ta.kind == TYPES_TY_NUMBER || ta.kind == TYPES_TY_BOOL;
            bool b_scalar = tb.kind == TYPES_TY_NUMBER || tb.kind == TYPES_TY_BOOL;
            if ((a_string && b_scalar) || (b_string && a_scalar))
                return sink_err(TEXT("type-operand"),
                                format("`+` joins two strings, given `{}` and `{}`: write a template, "
                                       "`` `Total: ${{n}}` `` for `\"Total: \" + n`",
                                       types_ty_text(&ta), types_ty_text(&tb)),
                                span, error);
            struct type_error_option refused = ids_refuse_op(TEXT("`+`"), &ta, &tb, span);
            if (refused.some) {
                *error = refused.value;
                return false;
            }
            return sink_err(TEXT("type-operand"),
                            format("`+` needs two numbers or two strings, given `{}` and `{}`",
                                   types_ty_text(&ta), types_ty_text(&tb)),
                            span, error);
        }
        case BIN_OP_SUB:
        case BIN_OP_MUL:
        case BIN_OP_DIV:
        case BIN_OP_REM: {
            struct type_error_option refused = ids_refuse_op(TEXT("arithmetic"), &ta, &tb, span);
            if (refused.some) {
                *error = refused.value;
                return false;
            }
            if (!a_number || !b_number)
                return sink_err(TEXT("type-operand"),
                                format("arithmetic needs numbers, given `{}` and `{}`", types_ty_text(&ta),
                                       types_ty_text(&tb)),
                                span, error);
            *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
            return true;
        }
        // Two strings compare as JavaScript's `IsLessThan` does: in
        // UTF-16 code-unit order (LLP 1088 D1).
        case BIN_OP_LT:
        case BIN_OP_LE:
        case BIN_OP_GT:
        case BIN_OP_GE: {
            struct type_error_option refused = ids_refuse_op(TEXT("ordering"), &ta, &tb, span);
            if (refused.some) {
                *error = refused.value;
                return false;
            }
            if (!((a_number && b_number) || (a_string && b_string)))
                return sink_err(TEXT("type-operand"),
                                format("comparison needs two numbers or two strings, given `{}` and `{}`",
                                       types_ty_text(&ta), types_ty_text(&tb)),
                                span, error);
            *out = (struct types_ty){.kind = TYPES_TY_BOOL};
            return true;
        }
        case BIN_OP_EQ:
        case BIN_OP_NE:
            TRY(ids_check_eq(&ta, &tb, expr_span(a), expr_span(b), span, shapes, error));
            if (!ids_can_unify_symmetric(&ta, &tb)) {
                *error = checks_option_compare_error(&ta, &tb, span);
                return false;
            }
            *out = (struct types_ty){.kind = TYPES_TY_BOOL};
            return true;
        case BIN_OP_AND:
        case BIN_OP_OR:
            if (ta.kind != TYPES_TY_BOOL || tb.kind != TYPES_TY_BOOL) {
                const char *sign = op == BIN_OP_AND ? "&&" : "||";
                return sink_err(TEXT("type-operand"),
                                format("`{}` needs bools, given `{}` and `{}`", sign, types_ty_text(&ta),
                                       types_ty_text(&tb)),
                                span, error);
            }
            *out = (struct types_ty){.kind = TYPES_TY_BOOL};
            return true;
        }
        UNREACHABLE("a binary operator is always one of the cases above");
    }
    case EXPR_TERNARY:
    case EXPR_MATCH: {
        struct types_ty_types_ty_pair arms_pair;
        TRY(inference_arms(e, scope, shapes, inference_infer, &arms_pair, error));
        struct types_ty_option unified = types_ty_unify(&arms_pair.first, &arms_pair.second);
        if (!unified.some) {
            *error = inference_disagree(e, &arms_pair.first, &arms_pair.second);
            return false;
        }
        *out = unified.value;
        return true;
    }
    case EXPR_PARSE_ID:
        return ids_infer_parse_id(e->parse_id.entity, e->parse_id.carrier, e->parse_id.expr, scope, shapes,
                                  out, error);
    case EXPR_ENUM_VARIANT:
        return tagged_enums_infer_variant(e->enum_variant.enum_name, e->enum_variant.variant,
                                          e->enum_variant.args, e->enum_variant.span, scope, shapes, out,
                                          error);
    case EXPR_ENUM_MATCH:
        return match_arms_infer_expr_match(e, e->enum_match.subject, e->enum_match.outcome,
                                           e->enum_match.arms, e->enum_match.span, scope, shapes, out, error);
    case EXPR_LET: {
        struct types_ty t;
        TRY(inference_infer(e->let.value, scope, shapes, &t, error));
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list names = {};
        struct slice_ref_types_ty_triple binding = {e->let.name, {.kind = REF_LOCAL, .local = 0}, t};
        PUSH(&names, binding);
        types_scope_push(&inner, names);
        return inference_infer(e->let.body, &inner, shapes, out, error);
    }
    case EXPR_TYPED: {
        struct types_ty t;
        TRY(inference_infer(e->typed.value, scope, shapes, &t, error));
        return types_ascribe(&t, e->typed.value, &e->typed.type, shapes, e->typed.span, scope, out, error);
    }
    case EXPR_ARROW:
        return sink_err(TEXT("type-arrow-position"),
                        TEXT("an arrow function is only the callback of `map`, `filter` or `sortBy`: "
                             "`xs.map((item, index) => …)`, `sortBy(xs, item => key)`"),
                        e->arrow.span, error);
    }
    UNREACHABLE("every expression kind is one of the cases above");
}

// contract/types/src/lists.rs
#include "types.h"

// The state of the `includes` and `indexOf` literal scan: which members the literal's enums
// declare, and whether the searched text is one of the literal items.
struct member_scan {
    struct slice value;
    const struct types_scope *scope;
    const struct types_shapes *shapes;
    bool found;
    bool known;
    struct slice_list members;
};

static bool built_argument(struct slice name, size_t i, struct slice want, const struct types_ty *given,
                           struct expr_list args, struct type_error *error) {
    return sink_err_for_type(
        given, TEXT("type-argument"),
        format("{} expects `{}`, given `{}`", idioms_argument(name, i), want, types_ty_text(given)),
        expr_span(&args.at[i]), error);
}

static bool scan_member(void *context, size_t, const struct expr *item, struct types_ty *out,
                        struct type_error *error) {
    struct member_scan *scan = context;
    if (!inference_infer(item, scan->scope, scan->shapes, out, error))
        return false;
    if (!scan->known)
        return true;
    if (item->kind == EXPR_STR) {
        scan->found |= slice_equal(item->str.text, scan->value);
        return true;
    }
    if (out->kind == TYPES_TY_ENUM) {
        EACH (m, out->enum_)
            if (!slice_list_has(scan->members, *m))
                PUSH(&scan->members, *m);
        return true;
    }
    scan->known = false;
    return true;
}

// lists.rs:16-42
bool lists_literal(struct expr_list items,
                   bool (*infer_item)(void *context, size_t, const struct expr *, struct types_ty *out,
                                      struct type_error *error),
                   void *context, struct types_ty *out, struct type_error *error) {
    struct types_ty item = {.kind = TYPES_TY_UNKNOWN};
    for (size_t i = 0; i < items.count; i++) {
        const struct expr *x = &items.at[i];
        struct types_ty t = {};
        if (!infer_item(context, i, x, &t, error))
            return false;
        if (!held_value(&t, x, TEXT("a list"), error))
            return false;
        if (types_ty_equal(&item, &t))
            continue;
        struct types_ty_option unified = types_ty_unify(&item, &t);
        if (!unified.some)
            return sink_err(TEXT("type-list-item"),
                            format("a list's items have one type: item {} is `{}`, the items before it `{}`",
                                   i + 1, types_ty_text(&t), types_ty_text(&item)),
                            expr_span(x), error);
        item = unified.value;
    }
    *out = item;
    return true;
}

// lists.rs:65-88
bool lists_scalar_count(const struct expr *text, struct syntax_span span, const struct types_scope *scope,
                        const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (types_scope_lookup(scope, TEXT("Array")).some || shapes->shadows_array)
        return sink_err(TEXT("type-argument"),
                        TEXT("This `Array` has no `.from(…)` method. Rename the binding to use "
                             "`Array.from(text).length`."),
                        span, error);
    struct types_ty ty = {};
    if (!inference_infer(text, scope, shapes, &ty, error))
        return false;
    if (!types_ty_is_string(&ty))
        return sink_err_for_type(
            &ty, TEXT("type-argument"),
            format(
                "`Array.from(text).length` expects a string, given `{}`. Use `.length` directly for a list.",
                types_ty_text(&ty)),
            expr_span(text), error);
    *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
    return true;
}

// lists.rs:94-154
bool lists_infer_length(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                        const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (args.count != 1)
        return sink_err(TEXT("type-arity"),
                        checks_call_arity(TEXT("length"), args.count, TEXTS(TEXT("string | list"))), span,
                        error);
    const struct expr *x = &args.at[0];
    struct types_ty t = {};
    if (!inference_infer(x, scope, shapes, &t, error))
        return false;
    bool field = false;
    struct types_ty ty = {.kind = TYPES_TY_NUMBER};
    switch (t.kind) {
    case TYPES_TY_STRING:
    case TYPES_TY_ENUM:
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST:
        break;
    case TYPES_TY_RECORD: {
        struct size_types_ty_ref_pair_option length = types_shapes_field(shapes, t.record, TEXT("length"));
        if (!length.some) {
            struct type_error e =
                types_shapes_unknown_field(shapes, t.record, TEXT("length"), expr_span(x), scope);
            e.message =
                format("`.length` counts a list or text, and `{}` is a record: {}", t.record, e.message);
            *error = e;
            return false;
        }
        field = true;
        ty = types_ty_clone(length.value.second);
        break;
    }
    default: {
        bool id = t.kind == TYPES_TY_ID;
        return sink_err_for_type(&t, TEXT("type-argument"),
                                 format("{} expects `string | list`, given `{}`{}",
                                        idioms_argument(TEXT("length"), 0), types_ty_text(&t),
                                        id ? TEXT(": `Id<T>` is opaque and has no `.length`; call "
                                                  "`formatId(...)` first if you need display text")
                                           : TEXT("")),
                                 expr_span(x), error);
    }
    }
    struct length_reads *reads = shapes->lengths;
    struct syntax_span_set *mine = field ? &reads->fields : &reads->counts;
    const struct syntax_span_set *other = field ? &reads->counts : &reads->fields;
    if (syntax_span_set_has(*other, span))
        return sink_err(TEXT("type-argument"),
                        TEXT("`.length` here reads a record's `length` field in one use and counts a list or "
                             "text in another: declare the prop's type"),
                        span, error);
    syntax_span_set_add(mine, span);
    *out = ty;
    return true;
}

// lists.rs:157-172
bool lists_is_list_op(enum stdlib f) {
    return f == STDLIB_MAP || f == STDLIB_FILTER || f == STDLIB_SORT_BY || f == STDLIB_JOIN
           || f == STDLIB_CONCAT || f == STDLIB_SLICE || f == STDLIB_INCLUDES || f == STDLIB_INDEX_OF
           || f == STDLIB_RANGE || f == STDLIB_FLAT || f == STDLIB_LENGTH;
}

// lists.rs:176-203
bool lists_infer_flat(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                      const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (args.count != 1)
        return sink_err(TEXT("type-arity"),
                        TEXT("`.flat()` takes no depth: it flattens one level, as `flat()` and `flat(1)` do; "
                             "two levels are `xs.flat().flat()`"),
                        span, error);
    const struct expr *list = &args.at[0];
    struct types_ty outer = {};
    if (!inference_infer(list, scope, shapes, &outer, error))
        return false;
    struct types_ty_option flattened = types_ty_flattened(&outer);
    if (flattened.some) {
        *out = flattened.value;
        return true;
    }
    if (outer.kind == TYPES_TY_LIST || outer.kind == TYPES_TY_BOUNDED_LIST) {
        const struct types_ty *item = outer.kind == TYPES_TY_LIST ? outer.list : outer.bounded_list.item;
        return sink_err(TEXT("type-argument"),
                        format("`.flat()` flattens a list of lists, given `{}[]`, whose items are not lists",
                               types_ty_text(item)),
                        expr_span(list), error);
    }
    return sink_err_for_type(
        &outer, TEXT("type-argument"),
        format("the value before `.flat` expects a list of lists, given `{}`", types_ty_text(&outer)),
        expr_span(list), error);
}

// lists.rs:207-241
bool lists_infer_range(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                       const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (args.count != 1)
        return sink_err(
            TEXT("type-arity"),
            format(
                "`range(n)` takes one argument, the count (`range(3)` is `[0, 1, 2]`), given {}; the numbers "
                "from `a` to `b - 1` are `range(b).slice(a)`, and a window of them `range(n).slice(a, b)`",
                args.count),
            span, error);
    const struct expr *n = &args.at[0];
    struct types_ty t = {};
    if (!inference_infer(n, scope, shapes, &t, error))
        return false;
    if (t.kind != TYPES_TY_NUMBER)
        return sink_err_for_type(
            &t, TEXT("type-argument"),
            format("argument 1 of `range` expects `number`, given `{}`", types_ty_text(&t)), expr_span(n),
            error);
    struct f64_option literal = literals_number_literal(n);
    if (literal.some && !(literal.value - trunc(literal.value) == 0.0 && literal.value >= 0.0))
        return sink_err(
            TEXT("type-argument"),
            format("`range(n)` counts from 0 to n - 1, so `n` is a whole number at least 0; given `{}`",
                   literal.value),
            expr_span(n), error);
    struct u32_option maximum = {};
    if (shapes->track_list_maxima)
        maximum = list_maximum_range_maximum(n, scope, shapes);
    *out = lists_list_with_bound(BOX((struct types_ty){.kind = TYPES_TY_NUMBER}), maximum);
    return true;
}

// lists.rs:247-406
bool lists_infer_built(enum stdlib f, struct expr_list args, struct syntax_span span,
                       const struct types_scope *scope, const struct types_shapes *shapes,
                       struct types_ty *out, struct type_error *error) {
    struct slice name = stdlib_name(f);
    struct slice_list params;
    switch (f) {
    case STDLIB_CONCAT:
        params = TEXTS(TEXT("list"), TEXT("list"));
        break;
    case STDLIB_SLICE:
        params = TEXTS(TEXT("string | list"), TEXT("number"), TEXT("number?"));
        break;
    default:
        params = TEXTS(TEXT("string | list"), TEXT("string | item"));
        break;
    }
    uint32_t required = 0;
    EACH (p, params)
        if (!slice_ends(*p, TEXT("?")))
            required++;
    if (args.count < required || args.count > params.count)
        return sink_err(TEXT("type-arity"), checks_call_arity(name, args.count, params), span, error);

    // A literal list searched for a literal string: the string is judged as `==` judges an operand,
    // against every member the items' enums declare together. It is refused only when no item could
    // equal it: each item is an enum without it or another literal.
    struct types_ty first = {};
    bool searched = args.count == 2 && args.at[0].kind == EXPR_LIST && args.at[1].kind == EXPR_STR
                    && (f == STDLIB_INCLUDES || f == STDLIB_INDEX_OF);
    if (searched) {
        const struct expr *needle = &args.at[1];
        struct member_scan scan = {
            .value = needle->str.text, .scope = scope, .shapes = shapes, .known = true};
        struct types_ty item = {};
        if (!lists_literal(args.at[0].list.items, scan_member, &scan, &item, error))
            return false;
        if (scan.known && scan.members.count && !scan.found) {
            struct types_ty members = {.kind = TYPES_TY_ENUM, .enum_ = scan.members};
            if (!enums_compare_literal(&members, needle, scope, shapes, error))
                return false;
        }
        if (shapes->track_list_maxima)
            first = (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST,
                                      .bounded_list = {BOX(item), args.at[0].list.items.count}};
        else
            first = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(item)};
        if (!types_shapes_bounded(shapes, &first, args.at[0].list.span, error))
            return false;
    } else if (!inference_infer(&args.at[0], scope, shapes, &first, error)) {
        return false;
    }

    switch (f) {
    case STDLIB_CONCAT: {
        struct types_ty second = {};
        if (!inference_infer(&args.at[1], scope, shapes, &second, error))
            return false;
        if (first.kind == TYPES_TY_UNKNOWN || second.kind == TYPES_TY_UNKNOWN) {
            *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
            return true;
        }
        bool first_list = first.kind == TYPES_TY_LIST || first.kind == TYPES_TY_BOUNDED_LIST;
        bool second_list = second.kind == TYPES_TY_LIST || second.kind == TYPES_TY_BOUNDED_LIST;
        if (first_list && second_list) {
            struct types_ty_option joined = types_ty_concatenated(&first, &second);
            if (!joined.some)
                return sink_err(TEXT("type-argument"),
                                format("`concat` joins two lists of one item type, given `{}` and `{}`{}",
                                       types_ty_text(&first), types_ty_text(&second),
                                       ids_mismatch_hint(&first, &second)),
                                expr_span(&args.at[1]), error);
            *out = joined.value;
            return true;
        }
        if (first.kind == TYPES_TY_STRING)
            return sink_err(TEXT("type-argument"),
                            TEXT("`concat` joins two lists; text joins with `+` or a template, `${a}${b}`"),
                            span, error);
        if (first_list)
            return built_argument(name, 1, types_ty_text(&first), &second, args, error);
        return built_argument(name, 0, TEXT("list"), &first, args, error);
    }
    case STDLIB_SLICE:
        for (size_t i = 1; i < args.count; i++) {
            struct types_ty t = {};
            if (!inference_infer(&args.at[i], scope, shapes, &t, error))
                return false;
            if (t.kind != TYPES_TY_NUMBER)
                return built_argument(name, i, TEXT("number"), &t, args, error);
        }
        switch (first.kind) {
        case TYPES_TY_ENUM:
            *out = (struct types_ty){.kind = TYPES_TY_STRING};
            return true;
        case TYPES_TY_STRING:
            *out = first;
            return true;
        case TYPES_TY_LIST:
            if (shapes->track_list_maxima)
                *out = lists_list_with_bound(first.list, list_maximum_slice_maximum(args));
            else
                *out = first;
            return true;
        case TYPES_TY_BOUNDED_LIST: {
            uint32_t max = first.bounded_list.maximum;
            struct u32_option slice = list_maximum_slice_maximum(args);
            if (slice.some && slice.value < max)
                max = slice.value;
            *out = (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST,
                                     .bounded_list = {first.bounded_list.item, max}};
            return true;
        }
        default:
            return built_argument(name, 0, TEXT("string | list"), &first, args, error);
        }
    default: {
        struct types_ty second = {};
        if (!inference_infer(&args.at[1], scope, shapes, &second, error))
            return false;
        struct types_ty found = {.kind = f == STDLIB_INDEX_OF ? TYPES_TY_NUMBER : TYPES_TY_BOOL};
        switch (first.kind) {
        case TYPES_TY_STRING:
        case TYPES_TY_ENUM:
            if (!types_ty_is_string(&second))
                return built_argument(name, 1, TEXT("string"), &second, args, error);
            *out = found;
            return true;
        case TYPES_TY_LIST:
        case TYPES_TY_BOUNDED_LIST: {
            const struct types_ty *item = first.kind == TYPES_TY_LIST ? first.list : first.bounded_list.item;
            struct types_ty_option unified = types_ty_unify(item, &second);
            if (!unified.some)
                return built_argument(name, 1, types_ty_text(item), &second, args, error);
            switch (unified.value.kind) {
            case TYPES_TY_STRING:
            case TYPES_TY_ENUM:
            case TYPES_TY_NUMBER:
            case TYPES_TY_BOOL:
                // A literal searched for, or searched in, is a member of the enum on the other side.
                if (!enums_compare_literal(item, &args.at[1], scope, shapes, error))
                    return false;
                if (args.at[0].kind == EXPR_LIST) {
                    EACH (value, args.at[0].list.items)
                        if (!enums_compare_literal(&second, value, scope, shapes, error))
                            return false;
                }
                *out = found;
                return true;
            case TYPES_TY_ID:
                if (types_ty_equal(item, &second)) {
                    *out = found;
                    return true;
                }
                break;
            default:
                break;
            }
            return sink_err_for_type(&unified.value, TEXT("type-argument"),
                                     format("`{}` finds a string, number or bool in a list, given `{}`: test "
                                            "a field, `xs.filter(x => x.id == id).length > 0`",
                                            name, types_ty_text(&unified.value)),
                                     expr_span(&args.at[1]), error);
        }
        default:
            return built_argument(name, 0, TEXT("string | list"), &first, args, error);
        }
    }
    }
}

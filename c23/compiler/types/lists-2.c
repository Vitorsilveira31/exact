// contract/types/src/lists.rs
#include "types.h"

static bool lists_infer_sort_by(struct expr_list args, struct syntax_span span,
                                const struct types_scope *scope, const struct types_shapes *shapes,
                                struct types_ty *out, struct type_error *error);

// lists.rs:409-530
bool lists_infer_call(enum stdlib f, struct expr_list args, struct syntax_span span,
                      const struct types_scope *scope, const struct types_shapes *shapes,
                      struct types_ty *out, struct type_error *error) {
    if (f == STDLIB_CONCAT || f == STDLIB_SLICE || f == STDLIB_INCLUDES || f == STDLIB_INDEX_OF)
        return lists_infer_built(f, args, span, scope, shapes, out, error);
    if (f == STDLIB_RANGE)
        return lists_infer_range(args, span, scope, shapes, out, error);
    if (f == STDLIB_FLAT)
        return lists_infer_flat(args, span, scope, shapes, out, error);
    if (f == STDLIB_LENGTH)
        return lists_infer_length(args, span, scope, shapes, out, error);
    struct slice name = stdlib_name(f);
    if (f == STDLIB_SORT_BY)
        return lists_infer_sort_by(args, span, scope, shapes, out, error);
    if (args.count != 2) {
        const char *signature = f == STDLIB_JOIN ? "(separator)" : "((item, index) => …)";
        return sink_err(TEXT("type-arity"),
                        format("`.{}(…)` takes 1 argument, `xs.{}{}`, given {}", name, name, signature,
                               args.count ? args.count - 1 : 0),
                        span, error);
    }
    const struct expr *list = &args.at[0];
    const struct expr *second = &args.at[1];
    struct types_ty listed;
    TRY(inference_infer(list, scope, shapes, &listed, error));
    struct types_ty item;
    if (listed.kind == TYPES_TY_LIST) {
        item = types_ty_clone(listed.list);
    } else if (listed.kind == TYPES_TY_BOUNDED_LIST) {
        item = types_ty_clone(listed.bounded_list.item);
    } else if (listed.kind == TYPES_TY_UNKNOWN) {
        item = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    } else {
        return sink_err_for_type(
            &listed, TEXT("type-argument"),
            format("{} expects a list, given `{}`", idioms_argument(name, 0), types_ty_text(&listed)),
            expr_span(list), error);
    }
    if (f == STDLIB_JOIN) {
        bool printable = item.kind == TYPES_TY_STRING || item.kind == TYPES_TY_ENUM
                         || item.kind == TYPES_TY_NUMBER || item.kind == TYPES_TY_BOOL
                         || item.kind == TYPES_TY_UNKNOWN;
        if (!printable)
            return sink_err(
                TEXT("type-argument"),
                format(
                    "`join` prints strings, numbers and bools, given `{}`: `map` each item to a string first",
                    types_ty_text(&listed)),
                expr_span(list), error);
        struct types_ty separator;
        TRY(inference_infer(second, scope, shapes, &separator, error));
        struct types_ty string = {.kind = TYPES_TY_STRING};
        if (!checks_can_unify(&string, &separator))
            return sink_err(
                TEXT("type-argument"),
                format("argument 2 of `join` expects `string`, given `{}`", types_ty_text(&separator)),
                expr_span(second), error);
        *out = string;
        return true;
    }
    struct expr_ref_types_scope_pair callback_pair;
    TRY(lists_callback(name, second, item, scope, &callback_pair, error));
    const struct expr *body = callback_pair.first;
    // `map(items, i => Row(item=i))`: the JSX habit. A declared shape's
    // name builds a record (`F(x=i)`, `F(f, x=…)`; LLP 1035.005.000 D3), a
    // value a callback may return.
    if (body->kind == EXPR_CALL) {
        struct slice callee = body->call.name;
        if (is_ascii_upper(slice_first(callee))
            && !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, callee)
            && !records_is_record_call(callee, shapes))
            return sink_err(TEXT("type-callback-view"),
                            format("a callback returns one value, not a view: repeat `{}` with `for x in xs "
                                   "key=x.id` under its parent",
                                   callee),
                            body->call.span, error);
    }
    struct types_ty result;
    TRY(inference_infer(body, &callback_pair.second, shapes, &result, error));
    if (f == STDLIB_MAP) {
        TRY(held_value(&result, body, TEXT("a mapped list"), error));
        if (listed.kind == TYPES_TY_UNKNOWN)
            *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        else
            *out = lists_list_with_bound(BOX(result), types_ty_list_maximum(&listed));
        return true;
    }
    if (result.kind != TYPES_TY_BOOL && result.kind != TYPES_TY_UNKNOWN) {
        // No truthiness: say the comparison the web's `filter` implied.
        struct slice compare;
        if (result.kind == TYPES_TY_STRING || result.kind == TYPES_TY_ENUM)
            compare = TEXT("compare it: `x.name != \"\"`");
        else if (result.kind == TYPES_TY_NUMBER)
            compare = TEXT("compare it: `x.count != 0`");
        else if (result.kind == TYPES_TY_OPTION)
            compare = TEXT("compare it: `x.note != none`");
        else if (result.kind == TYPES_TY_LIST || result.kind == TYPES_TY_BOUNDED_LIST)
            compare = TEXT("test it: `x.tags.length > 0`");
        else
            compare = TEXT("return a comparison");
        return sink_err(
            TEXT("type-argument"),
            format("a `filter` callback returns a bool, not `{}` (Contract has no truthiness); {}",
                   types_ty_text(&result), compare),
            expr_span(body), error);
    }
    *out = listed;
    return true;
}

// lists.rs:534-573
bool lists_callback(struct slice name, const struct expr *arrow, struct types_ty item,
                    const struct types_scope *scope, struct expr_ref_types_scope_pair *out,
                    struct type_error *error) {
    if (arrow->kind != EXPR_ARROW) {
        struct slice form = slice_is(name, "sortBy") ? TEXT("`sortBy(list, item => key)`")
                                                     : format("`{}(list, (item, index) => …)`", name);
        return sink_err(TEXT("type-argument"),
                        format("{} is an arrow function: {}", idioms_argument(name, 1), form),
                        expr_span(arrow), error);
    }
    struct slice_list params = arrow->arrow.params;
    if (params.count > 2 || (params.count == 2 && slice_equal(params.at[0], params.at[1])))
        return sink_err(TEXT("type-arrow-parameters"),
                        format("a `{}` callback takes the item and its index, two different names at most: "
                               "`(item, index) => …`",
                               name),
                        expr_span(arrow), error);
    struct types_scope inner = types_scope_clone(scope);
    struct types_ty kinds[2] = {item, {.kind = TYPES_TY_NUMBER}};
    struct slice_ref_types_ty_triple_list names = {};
    for (uint32_t i = 0; i < params.count; i++)
        PUSH(&names, {params.at[i], {.kind = REF_LOCAL, .local = 0}, kinds[i]});
    types_scope_push(&inner, names);
    *out = (struct expr_ref_types_scope_pair){arrow->arrow.body, inner};
    return true;
}

// lists.rs:578-642
// `sortBy(xs, x => key)` and `sortBy(xs, x => key, "desc")` (@ref LLP 1116.016 §5): a list's
// items in a stable order of one key, a number or a string, the direction a literal `"asc"` (the
// default) or `"desc"`.
static bool lists_infer_sort_by(struct expr_list args, struct syntax_span span,
                                const struct types_scope *scope, const struct types_shapes *shapes,
                                struct types_ty *out, struct type_error *error) {
    if (args.count < 2 || args.count > 3)
        return sink_err(TEXT("type-arity"),
                        format("`sortBy` takes a list, a key and an optional direction, `sortBy(xs, x => "
                               "x.name)` or `sortBy(xs, x => x.count, \"desc\")`, given {} argument{}",
                               args.count, args.count == 1 ? "" : "s"),
                        span, error);
    struct types_ty listed;
    TRY(inference_infer(&args.at[0], scope, shapes, &listed, error));
    struct types_ty item;
    if (listed.kind == TYPES_TY_LIST)
        item = types_ty_clone(listed.list);
    else if (listed.kind == TYPES_TY_BOUNDED_LIST)
        item = types_ty_clone(listed.bounded_list.item);
    else if (listed.kind == TYPES_TY_UNKNOWN)
        item = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    else
        return sink_err(TEXT("type-argument"),
                        format("argument 1 of `sortBy` expects a list, given `{}`", types_ty_text(&listed)),
                        expr_span(&args.at[0]), error);
    struct expr_ref_types_scope_pair callback_pair;
    TRY(lists_callback(TEXT("sortBy"), &args.at[1], item, scope, &callback_pair, error));
    const struct expr *body = callback_pair.first;
    struct types_ty key;
    TRY(inference_infer(body, &callback_pair.second, shapes, &key, error));
    if (key.kind != TYPES_TY_NUMBER && key.kind != TYPES_TY_STRING && key.kind != TYPES_TY_ENUM
        && key.kind != TYPES_TY_UNKNOWN) {
        if (key.kind == TYPES_TY_ID)
            return sink_err(TEXT("type-id-op"),
                            format("`sortBy` cannot order opaque `{}`: sort by another field or explicitly "
                                   "format with `formatId(...)`",
                                   types_ty_text(&key)),
                            expr_span(body), error);
        return sink_err(
            TEXT("type-argument"),
            format("a `sortBy` key is a number or a string, given `{}`: sort by one field (`x => x.name`); "
                   "to break its ties by another, sort by that one first, `sortBy(sortBy(xs, x => x.date), x "
                   "=> x.name)`, since `sortBy` keeps equal keys in order",
                   types_ty_text(&key)),
            expr_span(body), error);
    }
    if (args.count == 3) {
        const struct expr *dir = &args.at[2];
        if (!(dir->kind == EXPR_STR && (slice_is(dir->str.text, "asc") || slice_is(dir->str.text, "desc")))) {
            struct slice computed = dir->kind == EXPR_STR
                                        ? TEXT("")
                                        : TEXT("; a direction held in state picks one of two sorts: `dir == "
                                               "\"desc\" ? sortBy(xs, f, \"desc\") : sortBy(xs, f)`");
            return sink_err(TEXT("type-argument"),
                            format("argument 3 of `sortBy` is the direction, written `\"asc\"` (the default) "
                                   "or `\"desc\"`{}",
                                   computed),
                            expr_span(dir), error);
        }
    }
    *out = listed;
    return true;
}

// lists.rs:644-649
struct types_ty lists_list_with_bound(struct types_ty *item, struct u32_option maximum) {
    if (maximum.some)
        return (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST, .bounded_list = {item, maximum.value}};
    return (struct types_ty){.kind = TYPES_TY_LIST, .list = item};
}

// lists.rs:653-665
struct types_ty_option types_ty_concatenated(const struct types_ty *self, const struct types_ty *other) {
    if (self->kind == TYPES_TY_UNKNOWN || other->kind == TYPES_TY_UNKNOWN)
        return (struct types_ty_option){true, {.kind = TYPES_TY_UNKNOWN}};
    bool self_list = self->kind == TYPES_TY_LIST || self->kind == TYPES_TY_BOUNDED_LIST;
    bool other_list = other->kind == TYPES_TY_LIST || other->kind == TYPES_TY_BOUNDED_LIST;
    if (!self_list || !other_list)
        return (struct types_ty_option){};
    const struct types_ty *a = self->kind == TYPES_TY_LIST ? self->list : self->bounded_list.item;
    const struct types_ty *b = other->kind == TYPES_TY_LIST ? other->list : other->bounded_list.item;
    struct u32_option maximum = {};
    struct u32_option a_maximum = types_ty_list_maximum(self);
    struct u32_option b_maximum = types_ty_list_maximum(other);
    uint32_t sum;
    if (a_maximum.some && b_maximum.some && !__builtin_add_overflow(a_maximum.value, b_maximum.value, &sum))
        maximum = (struct u32_option){true, sum};
    struct types_ty_option unified = types_ty_unify(a, b);
    if (!unified.some)
        return (struct types_ty_option){};
    return (struct types_ty_option){true, lists_list_with_bound(BOX(unified.value), maximum)};
}

// lists.rs:668-682
struct types_ty_option types_ty_flattened(const struct types_ty *self) {
    if (self->kind == TYPES_TY_UNKNOWN)
        return (struct types_ty_option){true, {.kind = TYPES_TY_UNKNOWN}};
    if (self->kind != TYPES_TY_LIST && self->kind != TYPES_TY_BOUNDED_LIST)
        return (struct types_ty_option){};
    const struct types_ty *item = self->kind == TYPES_TY_LIST ? self->list : self->bounded_list.item;
    if (item->kind == TYPES_TY_LIST)
        return (struct types_ty_option){true,
                                        {.kind = TYPES_TY_LIST, .list = BOX(types_ty_clone(item->list))}};
    if (item->kind == TYPES_TY_BOUNDED_LIST) {
        struct u32_option maximum = {};
        struct u32_option self_maximum = types_ty_list_maximum(self);
        uint32_t product;
        if (self_maximum.some
            && !__builtin_mul_overflow(self_maximum.value, item->bounded_list.maximum, &product))
            maximum = (struct u32_option){true, product};
        return (struct types_ty_option){
            true, lists_list_with_bound(BOX(types_ty_clone(item->bounded_list.item)), maximum)};
    }
    if (item->kind == TYPES_TY_UNKNOWN)
        return (struct types_ty_option){true, {.kind = TYPES_TY_LIST, .list = BOX(types_ty_clone(item))}};
    return (struct types_ty_option){};
}

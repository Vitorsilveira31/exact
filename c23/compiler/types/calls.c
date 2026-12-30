// contract/types/src/calls.rs
#include "types.h"

static const struct slice SPLIT_READS_1[] = {TEXT("splitCollapsed"), TEXT("paneHidden")};
static const struct slice_list SPLIT_READS = {(void *)SPLIT_READS_1, 2, 0};

// The work of split_read: an expression, and whether it is read from the root (its derives apply).
struct split_work {
    const struct expr *expr;
    bool in_root;
};
struct split_work_list {
    struct split_work *at;
    uint32_t count, room;
};
struct split_derive_search {
    const struct ast_binding_list *derives;
    struct slice_set *bindings;
    struct split_work_list *work;
};

static size_t calls_capture_count(const struct ast_action *action);

// calls.rs:24-30
struct stdlib_option calls_resolve_stdlib(struct slice name) {
    if (slice_equal(name, BUILTIN_FLAT))
        return (struct stdlib_option){true, STDLIB_FLAT};
    if (slice_equal(name, BUILTIN_MAP))
        return (struct stdlib_option){true, STDLIB_MAP};
    return stdlib_from_name(name);
}

// calls.rs:36-55
bool calls_split_name(const struct expr *name, struct slice call, const struct types_shapes *shapes,
                      struct type_error *error) {
    if (name->kind == EXPR_STR && slice_size_map_has(shapes->route_splits, name->str.text))
        return true;
    struct slice_list declared = {};
    EACH (route, shapes->route_splits)
        PUSH(&declared, format("`{}`", route->key));
    struct slice text = declared.count ? format("The app declares {}.", slice_join(declared, TEXT(", ")))
                                       : TEXT("Declare one with `split` on a route's line.");
    return sink_err(TEXT("type-argument"),
                    format("{} takes the literal name of a declared split. {}", call, text), expr_span(name),
                    error);
}

// The read a call of `name` is, when the app declares no `fn` of that name (LLP 1017 P5).
static struct slice_option split_read_of(struct slice name, const struct types_shapes *shapes) {
    if (slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name))
        return (struct slice_option){};
    EACH (read, SPLIT_READS)
        if (slice_equal(*read, name))
            return (struct slice_option){true, *read};
    return (struct slice_option){};
}

static bool split_no_call(void *context, struct slice name, struct syntax_span span) {
    (void)context;
    (void)name;
    (void)span;
    return false;
}

// Every free name of a root derive is read through its own expression, once.
static bool split_derive_hit(void *context, struct slice name) {
    struct split_derive_search *search = context;
    EACH (d, *search->derives) {
        if (slice_equal(d->name, name)) {
            if (slice_set_add(search->bindings, d->name))
                PUSH(search->work, ((struct split_work){&d->expr, true}));
            break;
        }
    }
    return false;
}

// calls.rs:59-104
// Root slots and guards run before the split resource settles. A file
// function can call other functions but cannot read the root's derives.
struct slice_syntax_span_pair_option calls_split_read(const struct ast_file *file,
                                                      const struct types_shapes *shapes,
                                                      const struct expr *expr) {
    if (!shapes->route_splits.count)
        return (struct slice_syntax_span_pair_option){};
    const struct ast_binding_list *derives = &file->components.at[0].derives;
    struct split_work_list work = {};
    struct slice_set functions = {};
    struct slice_set bindings = {};
    PUSH(&work, ((struct split_work){expr, true}));
    for (struct split_work *top = POP(&work); top; top = POP(&work)) {
        const struct expr *e = top->expr;
        bool in_root = top->in_root;
        EACH (node, expr_walk(e)) {
            const struct expr *call = *node;
            if (call->kind != EXPR_CALL)
                continue;
            struct slice name = call->call.name;
            struct slice_option read = split_read_of(name, shapes);
            if (read.some)
                return (struct slice_syntax_span_pair_option){true, {read.value, call->call.span}};
            if (slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)
                && slice_set_add(&functions, name)) {
                EACH (f, file->fns) {
                    if (slice_equal(f->name, name)) {
                        PUSH(&work, ((struct split_work){&f->body, false}));
                        break;
                    }
                }
            }
        }
        if (in_root && derives->count) {
            struct split_derive_search search = {derives, &bindings, &work};
            dependencies_first_free(e, split_no_call, nullptr, split_derive_hit, &search);
        }
    }
    return (struct slice_syntax_span_pair_option){};
}

// calls.rs:108-346
// Keep call-specific temporaries out of the recursive frame for other expressions.
bool calls_infer_call(struct slice name, struct expr_list args, struct syntax_span span,
                      const struct types_scope *scope, const struct types_shapes *shapes,
                      struct types_ty *out, struct type_error *error) {
    if (slice_equal(name, COMPOSITE_KEY) || slice_equal(name, LOCAL_ID_KEY)) {
        // Compiler-generated key expressions always produce text.
        EACH (arg, args) {
            struct types_ty ignored;
            TRY(inference_infer(arg, scope, shapes, &ignored, error));
        }
        *out = (struct types_ty){TYPES_TY_STRING};
        return true;
    }
    if (slice_equal(name, BUILTIN_SOME) && args.count == 1) {
        struct types_ty held;
        TRY(inference_infer(&args.at[0], scope, shapes, &held, error));
        if (held.kind == TYPES_TY_OPTION)
            *out = held;
        else
            *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX(held)};
        return true;
    }
    if (slice_equal(name, ARRAY_FROM_LENGTH) && args.count == 1)
        return lists_scalar_count(&args.at[0], span, scope, shapes, out, error);
    if (slice_is(name, "formatId") && !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name))
        return ids_infer_format_id(args, span, scope, shapes, out, error);
    if (slice_is(name, "splitCollapsed") && !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)) {
        if (args.count == 2 && args.at[1].kind == EXPR_STR) {
            struct types_ty router;
            TRY(inference_infer(&args.at[0], scope, shapes, &router, error));
            if (types_ty_equal(&router, &(struct types_ty){TYPES_TY_RECORD, .record = TEXT("Router")})
                && slice_size_map_has(shapes->route_splits, args.at[1].str.text)) {
                *out = (struct types_ty){TYPES_TY_BOOL};
                return true;
            }
        }
        return sink_err(TEXT("type-argument"),
                        TEXT("splitCollapsed takes a router and the literal name of a declared split, as in "
                             "splitCollapsed(nav, \"home\")"),
                        span, error);
    }
    if (slice_is(name, "paneHidden") && !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)) {
        if (args.count != 2)
            return sink_err(TEXT("type-argument"),
                            TEXT("paneHidden takes a router and the literal name of a declared split, as in "
                                 "paneHidden(nav, \"home\")"),
                            span, error);
        struct types_ty router;
        TRY(inference_infer(&args.at[0], scope, shapes, &router, error));
        if (!types_ty_equal(&router, &(struct types_ty){TYPES_TY_RECORD, .record = TEXT("Router")}))
            return sink_err(TEXT("type-argument"), TEXT("paneHidden takes a router first"),
                            expr_span(&args.at[0]), error);
        TRY(calls_split_name(&args.at[1], name, shapes, error));
        *out = (struct types_ty){TYPES_TY_BOOL};
        return true;
    }
    if (slice_is(name, "path") && !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)) {
        TRY(params_check_path(args, span, scope, shapes, error));
        *out = (struct types_ty){TYPES_TY_STRING};
        return true;
    }
    if (strings_is_text_call(name, span, scope, shapes))
        return strings_check_call(args, span, scope, shapes, out, error);
    struct types_ty_type_error_result_option failed = failure_check(name, args, span, scope, shapes);
    if (failed.some) {
        if (!failed.value.ok) {
            *error = failed.value.error;
            return false;
        }
        *out = failed.value.value;
        return true;
    }
    struct ref_types_ty_list_option_pair_option binding =
        calls_action_binding(name, args, span, scope, shapes);
    if (binding.some)
        return component_action_call(name, binding.value.first, binding.value.second, args, span, scope,
                                     shapes, out, error);
    if (records_builds_record(name, args, span, scope, shapes))
        return records_infer_record(name, args, span, scope, shapes, out, error);
    struct types_ty_list_types_ty_pair *fn = slice_types_ty_list_types_ty_pair_map_get(shapes->fns, name);
    if (fn) {
        // A `fn` (LLP 1017 P5): typed like a roster call.
        struct types_ty_list params = fn->first;
        if (args.count != params.count) {
            struct slice_list spellings = {};
            EACH (p, params)
                PUSH(&spellings, types_ty_text(p));
            return sink_err(TEXT("type-arity"),
                            format("{}{}", checks_call_arity(name, args.count, spellings),
                                   shadows_note(name, (struct slice_option){}, shapes)),
                            span, error);
        }
        for (uint32_t i = 0; i < args.count; i++) {
            const struct expr *arg = &args.at[i];
            const struct types_ty *want = &params.at[i];
            struct types_ty t;
            TRY(inference_infer(arg, scope, shapes, &t, error));
            if (!enums_accepts_expr(want, arg, &t, scope, shapes)) {
                struct slice hint = ids_mismatch_hint(want, &t);
                return sink_err(TEXT("type-argument"),
                                format("{} expects `{}`, given `{}`{}{}", idioms_argument(name, i),
                                       types_ty_text(want), types_ty_text(&t),
                                       shadows_note(name, (struct slice_option){}, shapes), hint),
                                expr_span(arg), error);
            }
        }
        *out = types_ty_clone(&fn->second);
        return true;
    }
    if (slice_is(name, "localId"))
        return sink_err(TEXT("type-argument"),
                        TEXT("Declare a private target with `derive fieldID = localId(\"field\")`, then use "
                             "`id=fieldID` and `focus(fieldID)` in that component."),
                        span, error);
    struct stdlib_option op = calls_resolve_stdlib(name);
    if (op.some && lists_is_list_op(op.value))
        return lists_infer_call(op.value, args, span, scope, shapes, out, error);
    if (op.some) {
        enum stdlib f = op.value;
        TRY(routes_not_the_router(f, args, scope, shapes, span, error));
        TRY(routes_require_table(f, shapes, span, error));
        TRY(geometry_check_call(f, args, scope, shapes, span, error));
        // Trailing optional parameters (`slice`'s `end`) may be
        // omitted from a call the roster resolved; lowering fills
        // their defaults (LLP 1088 D2).
        struct slice_list params = stdlib_params(f);
        size_t min_arity = stdlib_min_arity(f);
        if (args.count < min_arity || args.count > params.count) {
            struct slice_list spellings = {};
            for (uint32_t i = 0; i < params.count; i++) {
                bool optional = i >= min_arity;
                PUSH(&spellings, format("{}{}", checks_roster_spelling(f, i, params.at[i]),
                                        optional ? TEXT("?") : TEXT("")));
            }
            return sink_err(TEXT("type-arity"), checks_call_arity(name, args.count, spellings), span, error);
        }
        bool need_first = f == STDLIB_FIRST || f == STDLIB_AT;
        struct types_ty_option first_ty = {};
        for (uint32_t i = 0; i < args.count; i++) {
            const struct expr *arg = &args.at[i];
            struct slice spec = params.at[i];
            // String literals that end in a digit range (`formatNumber`'s
            // code or fraction digits) dispatch on the style when known so
            // `formatNumber(x, "decimal", n)` asks for a digit literal rather
            // than listing ISO 4217 currency codes.
            struct slice last = spec;
            struct slice before, after;
            if (slice_rsplit_once(spec, TEXT(" | "), &before, &after))
                last = after;
            struct slice_slice_pair range = {};
            bool has_range = slice_split_once(last, TEXT("..="), &range.first, &range.second);
            if (slice_starts(spec, TEXT("\"")) && has_range) {
                bool fraction_style =
                    f == STDLIB_FORMAT_NUMBER && i == 2 && args.count > 1 && args.at[1].kind == EXPR_STR
                    && (slice_is(args.at[1].str.text, "decimal") || slice_is(args.at[1].str.text, "percent"));
                bool no_third_arg_style =
                    f == STDLIB_FORMAT_NUMBER && i == 2 && args.count > 1 && args.at[1].kind == EXPR_STR
                    && (slice_is(args.at[1].str.text, "compact") || slice_is(args.at[1].str.text, "file"));
                if (fraction_style) {
                    if (arg->kind == EXPR_STR)
                        TRY(literals_currency_code(args, span, error));
                    TRY(literals_digits_argument(name, i, range, arg, error));
                    continue;
                }
                if (no_third_arg_style) {
                    TRY(literals_currency_code(args, span, error));
                    continue;
                }
                if (arg->kind == EXPR_NUMBER) {
                    TRY(literals_digits_argument(name, i, range, arg, error));
                    continue;
                }
            }
            if (slice_starts(spec, TEXT("\""))) {
                if (slice_contains(spec, TEXT("..="))) {
                    struct slice_list pieces = slice_split(spec, TEXT(" | "));
                    RETAIN(c, &pieces, slice_starts(*c, TEXT("\"")));
                    TRY(literals_literal_argument(name, i, slice_join(pieces, TEXT(" | ")), arg, error));
                } else {
                    TRY(literals_literal_argument(name, i, spec, arg, error));
                }
                continue;
            }
            struct slice_slice_pair whole = {};
            if (slice_split_once(spec, TEXT("..="), &whole.first, &whole.second)) {
                TRY(literals_digits_argument(name, i, whole, arg, error));
                continue;
            }
            struct types_ty t;
            TRY(inference_infer(arg, scope, shapes, &t, error));
            struct size_option offset_param = checks_offset_param(f);
            bool offset = offset_param.some && offset_param.value == i;
            if (offset && checks_names_a_language(arg))
                return sink_err(
                    TEXT("type-format-style"),
                    format(
                        "{} is the offset in minutes (0 for a day key) or a time zone such as "
                        "`\"America/New_York\"`. The app supplies the language. Choose {} for argument {}.",
                        idioms_argument(name, i), params.at[i + 1], i + 2),
                    expr_span(arg), error);
            if (!checks_roster_accepts(f, spec, &t) && !(offset && types_ty_is_string(&t))) {
                // @ref LLP 1116.016 D5 — the web's `String.prototype.at`.
                struct slice text;
                if (f == STDLIB_AT && i == 0 && types_ty_is_string(&t))
                    text = TEXT(": for text, `s.slice(i, i + 1)`, `\"\"` past the end");
                else if (offset)
                    text = TEXT(": pass minutes east of UTC, or a `string` that names a time zone");
                else
                    text = TEXT("");
                return sink_err_for_type(&t, TEXT("type-argument"),
                                         format("{} expects `{}`, given `{}`{}", idioms_argument(name, i),
                                                checks_roster_spelling(f, i, spec), types_ty_text(&t), text),
                                         expr_span(arg), error);
            }
            if (need_first && i == 0)
                first_ty = (struct types_ty_option){true, t};
        }
        TRY(routes_location(f, args, scope, shapes, error));
        if (f == STDLIB_FORMAT_NUMBER)
            TRY(literals_currency_code(args, span, error));
        if (f == STDLIB_FIRST_GRAPHEMES)
            TRY(literals_whole_count(name, 1, &args.at[1], error));
        // `first(list<T>)` is `option<T>` (LLP 1054.000 C4).
        // `at(list<T>, number)` is `option<T>` (LLP 1006 §3).
        if ((f == STDLIB_FIRST || f == STDLIB_AT) && first_ty.some) {
            const struct types_ty *list = &first_ty.value;
            if (list->kind == TYPES_TY_LIST) {
                *out = (struct types_ty){TYPES_TY_OPTION, .option = list->list};
                return true;
            }
            if (list->kind == TYPES_TY_BOUNDED_LIST) {
                *out = (struct types_ty){TYPES_TY_OPTION, .option = list->bounded_list.item};
                return true;
            }
        }
        *out = types_ty_from_roster(stdlib_returns(f));
        return true;
    }
    TRY(account_other(name, span, error));
    *error = calls_unknown_function(name, scope, shapes, span);
    return false;
}

// calls.rs:361-367
// How many of a lifted action's parameters are its hidden captures: they lead.
static size_t calls_capture_count(const struct ast_action *action) {
    size_t count = 0;
    while (count < action->params.count && slice_starts(action->params.at[count].name, TYPES_CALLS_CAPTURE))
        count++;
    return count;
}

// calls.rs:369-374
struct size_list_option calls_captures(const struct ast_component *c) {
    struct size_list counts = {};
    bool any = false;
    EACH (a, c->actions) {
        size_t n = calls_capture_count(a);
        any |= n > 0;
        PUSH(&counts, n);
    }
    return any ? (struct size_list_option){true, counts} : (struct size_list_option){};
}

// calls.rs:377-387
size_t types_scope_action_captures(const struct types_scope *self, struct ref target) {
    if (target.kind != REF_ACTION || !self->action_captures.some)
        return 0;
    struct size_list counts = self->action_captures.value;
    return target.action < counts.count ? counts.at[target.action] : 0;
}

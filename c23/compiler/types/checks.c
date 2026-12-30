// contract/types/src/checks.rs
#include "types.h"

static void checks_calls_in(const struct expr *e, struct slice_size_map indices, struct size_list *out);

// checks.rs:21-32
bool checks_roster_accepts(enum stdlib f, struct slice spec, const struct types_ty *t) {
    if (slice_is(spec, "any")) {
        if (f == STDLIB_IS_EMPTY)
            return t->kind == TYPES_TY_STRING || t->kind == TYPES_TY_ENUM || t->kind == TYPES_TY_LIST
                   || t->kind == TYPES_TY_BOUNDED_LIST;
        if (f == STDLIB_TO_STRING)
            return t->kind == TYPES_TY_NUMBER || t->kind == TYPES_TY_STRING || t->kind == TYPES_TY_ENUM
                   || t->kind == TYPES_TY_BOOL;
        if (f == STDLIB_FIRST || f == STDLIB_AT)
            return t->kind == TYPES_TY_LIST || t->kind == TYPES_TY_BOUNDED_LIST;
    }
    return types_ty_matches_roster(t, spec);
}

// checks.rs:35-42
struct size_option checks_offset_param(enum stdlib f) {
    if (f == STDLIB_FORMAT_TIME || f == STDLIB_FORMAT_DATE)
        return (struct size_option){true, 1};
    if (f == STDLIB_FORMAT_DAY)
        return (struct size_option){true, 2};
    return (struct size_option){};
}

// checks.rs:48-56
bool checks_names_a_language(const struct expr *arg) {
    if (arg->kind != EXPR_STR)
        return false;
    struct slice text = arg->str.text;
    uint32_t dash = slice_find(text, TEXT("-"), 0);
    struct slice language = dash == NONE ? text : slice_to(text, dash);
    for (uint32_t i = 0; i < language.length; i++)
        if (language.at[i] < 'a' || language.at[i] > 'z')
            return false;
    bool short_tag = language.length == 2 || (language.length == 3 && language.length < text.length);
    return short_tag && !slice_in(language, "gb", "nz");
}

// checks.rs:59-72
struct slice checks_roster_spelling(enum stdlib f, size_t i, struct slice spec) {
    struct size_option offset = checks_offset_param(f);
    if (offset.some && offset.value == i)
        return TEXT("number | string");
    if (slice_is(spec, "any")) {
        if (f == STDLIB_LENGTH || f == STDLIB_IS_EMPTY)
            return TEXT("string | list");
        if (f == STDLIB_TO_STRING)
            return TEXT("number | string | bool");
        if (f == STDLIB_FIRST || f == STDLIB_AT)
            return TEXT("list");
    }
    // The ISO 4217 codes `"currency"` takes (LLP 1116 D8), too many to spell here.
    if (f == STDLIB_FORMAT_NUMBER && slice_starts(spec, TEXT("\"USD\"")))
        return TEXT("\"USD\" | \"EUR\" | … | 0..=100");
    return spec;
}

// Depth-first walk of the call graph from `index`. `states` holds 0 for an unvisited function, 1 for
// one on the path, 2 for one done; a done subgraph stays done across roots, since shared helpers
// would otherwise take exponential work. Returns true when a call closes a cycle, and writes the
// path of that cycle to `cycle`.
static bool checks_visit(size_t index, const struct size_list_list *graph, uint8_t *states,
                         struct size_list *path, struct size_list *cycle) {
    if (states[index] == 2)
        return false;
    if (states[index] == 1) {
        PUSH(path, index);
        *cycle = size_list_clone(*path);
        return true;
    }
    states[index] = 1;
    PUSH(path, index);
    EACH (callee, graph->at[index])
        if (checks_visit(*callee, graph, states, path, cycle))
            return true;
    POP(path);
    states[index] = 2;
    return false;
}

// checks.rs:75-135
bool checks_check_function_cycles(const struct ast_file *file, struct type_error *error) {
    struct slice_size_map indices = {};
    for (uint32_t i = 0; i < file->fns.count; i++)
        slice_size_map_put(&indices, file->fns.at[i].name, i);
    struct size_list_list graph = {};
    EACH (f, file->fns) {
        struct size_list calls = {};
        checks_calls_in(&f->body, indices, &calls);
        PUSH(&graph, calls);
    }
    uint8_t *states = allocate(file->fns.count * sizeof *states);
    struct size_list path = {};
    for (uint32_t i = 0; i < file->fns.count; i++) {
        struct size_list cycle = {};
        if (!checks_visit(i, &graph, states, &path, &cycle))
            continue;
        struct slice_list names = {};
        EACH (index, cycle)
            PUSH(&names, file->fns.at[*index].name);
        const struct fn_decl *f = &file->fns.at[i];
        return sink_err(
            TEXT("type-fn-recursive"),
            format("`fn {}` calls itself ({}): a fn is expanded where it is called, so it cannot recurse — "
                   "a traversal is the data crate's",
                   f->name, slice_join(names, TEXT(" → "))),
            f->span, error);
    }
    return true;
}

// checks.rs:138-143
// Function calls in expression order, excluding calls outside the authored graph.
static void checks_calls_in(const struct expr *e, struct slice_size_map indices, struct size_list *out) {
    EACH (walked, expr_walk(e)) {
        const struct expr *call = *walked;
        if (call->kind != EXPR_CALL)
            continue;
        size_t *index = slice_size_map_get(indices, call->call.name);
        if (index)
            PUSH(out, *index);
    }
}

// checks.rs:148-167
bool checks_can_unify(const struct types_ty *a, const struct types_ty *b) {
    if (a->kind == TYPES_TY_STRING && b->kind == TYPES_TY_ENUM)
        return true;
    if (a->kind == TYPES_TY_ID && b->kind == TYPES_TY_ID && a->id.carrier == ID_CARRIER_STRING
        && b->id.carrier == ID_CARRIER_NUMBER && slice_equal(a->id.entity, b->id.entity))
        return true;
    if (a->kind == TYPES_TY_ENUM && b->kind == TYPES_TY_ENUM) {
        EACH (value, b->enum_)
            if (!slice_list_has(a->enum_, *value))
                return false;
        return true;
    }
    if (a->kind == TYPES_TY_UNKNOWN || b->kind == TYPES_TY_UNKNOWN)
        return true;
    if (a->kind == TYPES_TY_OPTION && b->kind == TYPES_TY_OPTION)
        return checks_can_unify(a->option, b->option);
    if (a->kind == TYPES_TY_LIST && b->kind == TYPES_TY_LIST)
        return checks_can_unify(a->list, b->list);
    if (a->kind == TYPES_TY_LIST && b->kind == TYPES_TY_BOUNDED_LIST)
        return checks_can_unify(a->list, b->bounded_list.item);
    if (a->kind == TYPES_TY_BOUNDED_LIST && b->kind == TYPES_TY_BOUNDED_LIST)
        return b->bounded_list.maximum <= a->bounded_list.maximum
               && checks_can_unify(a->bounded_list.item, b->bounded_list.item);
    if (a->kind == TYPES_TY_ACTION && b->kind == TYPES_TY_ACTION) {
        if (!a->action.some || !b->action.some)
            return true;
        const struct types_ty_list *x = &a->action.value;
        const struct types_ty_list *y = &b->action.value;
        if (x->count != y->count)
            return false;
        for (uint32_t i = 0; i < x->count; i++)
            if (!checks_can_unify(&x->at[i], &y->at[i]))
                return false;
        return true;
    }
    return types_ty_equal(a, b);
}

// checks.rs:170-206
struct slice checks_call_arity(struct slice name, size_t given, struct slice_list params) {
    uint32_t required = 0;
    EACH (param, params)
        if (!slice_ends(*param, TEXT("?")))
            required++;
    // A trailing optional parameter is spelled `number?` (LLP 1088 D2).
    struct slice count = format("{}", params.count);
    if (required != params.count)
        count = format("{} to {}", required, params.count);
    if (idioms_is_method(name) && params.count) {
        // `x.slice(…)` counts what is in its parentheses (LLP 1116.015 D2).
        struct slice_list rest = SUBLIST(params, 1, params.count);
        uint32_t method_required = required > 0 ? required - 1 : 0;
        struct slice rest_count = format("{}", rest.count);
        if (method_required != rest.count)
            rest_count = format("{} to {}", method_required, rest.count);
        struct slice receiver = params.at[0];
        if (slice_contains(params.at[0], TEXT(" ")))
            receiver = format("({})", params.at[0]);
        return format("`.{}(…)` takes {} argument(s), given {}; expected `{}.{}({})`", name, rest_count,
                      given > 0 ? given - 1 : 0, receiver, name, slice_join(rest, TEXT(", ")));
    }
    return format("`{}` takes {} argument(s), given {}; expected `{}({})`", name, count, given, name,
                  slice_join(params, TEXT(", ")));
}

// checks.rs:209-233
struct type_error types_shapes_unknown_type(const struct types_shapes *self, struct slice name,
                                            struct syntax_span span) {
    struct slice_list primitives =
        TEXTS(TEXT("number"), TEXT("string"), TEXT("bool"), TEXT("unit"), TEXT("action"));
    struct slice_list listed = {};
    EACH (primitive, primitives)
        PUSH(&listed, format("`{}`", *primitive));
    EACH (entry, self->map)
        if (!slice_list_has(primitives, entry->key))
            PUSH(&listed, format("`{}`", entry->key));
    struct slice names = slice_join(listed, TEXT(", "));
    struct slice message;
    if (slice_is(name, "boolean"))
        message = format("unknown type `boolean`: write `bool` instead; known named types: {}", names);
    else if (slice_is(name, "sizing"))
        message =
            TEXT("`sizing` is the type of one prop, `style: sizing?`, which lets a call size the component");
    else
        message = format("unknown type `{}`; known named types: {}", name, names);
    return type_error_new(TEXT("type-unknown"), message, span);
}

// checks.rs:235-267
struct type_error types_shapes_unknown_field(const struct types_shapes *self, struct slice shape,
                                             struct slice field, struct syntax_span span,
                                             const struct types_scope *scope) {
    if (scope->probing)
        return type_error_new(TEXT("type-unknown-field"), (struct slice){}, span);
    struct slice_types_ty_pair_list fields = {};
    struct slice_types_ty_pair_list *found = slice_slice_types_ty_pair_list_map_get(self->map, shape);
    if (found)
        fields = *found;
    struct slice_list candidates = {};
    struct slice_list listed = {};
    EACH (candidate, fields) {
        PUSH(&candidates, candidate->first);
        PUSH(&listed, format("`{}`", candidate->first));
    }
    struct slice names = slice_join(listed, TEXT(", "));
    struct slice hint;
    if (selection_is_character(shape, field))
        hint = TEXT("its type is the built-in `CharacterRange`: rename the app's type of that name");
    else if (fields.count == 0)
        hint = TEXT("this shape declares no fields");
    else
        hint = format("available fields: {}", names);
    struct slice guess = {};
    struct slice_option suggestion = spelling_suggestion(field, candidates);
    if (suggestion.some)
        guess = format("; did you mean `{}`?", suggestion.value);
    return type_error_new(TEXT("type-unknown-field"),
                          format("`{}` has no field `{}`; {}{}", shape, field, hint, guess), span);
}

// The item type of a list, an option or a bounded list, or null for any other type.
static const struct type_expr *checks_wrapped_item(const struct type_expr *ty) {
    switch (ty->kind) {
    case TYPE_EXPR_OPTION:
        return ty->option.item;
    case TYPE_EXPR_LIST:
        return ty->list.item;
    case TYPE_EXPR_BOUNDED_LIST:
        return ty->bounded_list.item;
    default:
        return nullptr;
    }
}

// checks.rs:273-340
// Reject shape cycles before lowering recursively materializes plan types.
// The walk keeps its own stack, so a long acyclic chain of shapes reaches
// the depth refusal instead of exhausting the native one.
bool checks_check_shape_cycles(const struct ast_file *file, const struct types_shapes *shapes,
                               struct type_error *error) {
    struct slice_size_map indices = {};
    for (uint32_t i = 0; i < file->shapes.count; i++)
        slice_size_map_put(&indices, file->shapes.at[i].name, i);
    // 0: unvisited, 1: on the path, 2: done.
    uint8_t *states = allocate(file->shapes.count * sizeof *states);
    for (uint32_t root = 0; root < file->shapes.count; root++) {
        if (states[root] != 0)
            continue;
        // The path from `root`, each shape with the next field to follow.
        struct size_size_pair_list path = {};
        PUSH(&path, ((struct size_size_pair){root, 0}));
        states[root] = 1;
        while (path.count) {
            struct size_size_pair *top = LAST(path);
            size_t index = top->first;
            size_t cursor = top->second;
            top->second++;
            const struct ast_shape_decl *shape = &file->shapes.at[index];
            if (cursor >= shape->fields.count) {
                states[index] = 2;
                POP(&path);
                continue;
            }
            const struct ast_field *field = &shape->fields.at[cursor];
            // Wrapper types still depend on their leaf shape. Ask the same
            // resolver as field typing: primitive names take precedence even if
            // an authored shape has that spelling.
            const struct type_expr *leaf = &field->ty;
            for (const struct type_expr *item; (item = checks_wrapped_item(leaf));)
                leaf = item;
            struct types_ty resolved = {};
            TRY(types_shapes_resolve(shapes, leaf, &resolved, error));
            if (resolved.kind != TYPES_TY_RECORD)
                continue;
            size_t *found = slice_size_map_get(indices, resolved.record);
            if (!found)
                continue;
            size_t next = *found;
            if (states[next] == 0) {
                states[next] = 1;
                PUSH(&path, ((struct size_size_pair){next, 0}));
            } else if (states[next] == 1) {
                size_t start = 0;
                for (size_t j = 0; j < path.count; j++)
                    if (path.at[j].first == next) {
                        start = j;
                        break;
                    }
                struct slice_list cycle = {};
                for (size_t j = start; j < path.count; j++)
                    PUSH(&cycle, file->shapes.at[path.at[j].first].name);
                PUSH(&cycle, resolved.record);
                return sink_err(
                    TEXT("type-shape-recursive"),
                    format("shape field `{}` makes a recursive type cycle ({}); plan values are finite "
                           "trees",
                           field->name, slice_join(cycle, TEXT(" -> "))),
                    field->span, error);
            }
        }
    }
    return true;
}

// checks.rs:347-360
struct u32_u8_pair_types_scope_map_bool_pair checks_owner_scopes(const struct ast_component *c,
                                                                 const struct component_types *ct,
                                                                 const struct types *types) {
    struct u32_u8_pair_types_scope_map scopes = {};
    struct types_scope scope = types_component_scope(types, c, ct);
    bool complete = checks_collect_owner_scopes(c->view, &scope, &types->shapes, &scopes);
    return (struct u32_u8_pair_types_scope_map_bool_pair){scopes, complete};
}

// checks.rs:363-373
struct u32_u8_pair_types_scope_map checks_owned_scopes(const struct ast_component *c,
                                                       const struct component_types *ct,
                                                       const struct types *types,
                                                       struct inline_owner_list owners) {
    EACH (owner, owners)
        if (owner->kind == INLINE_OWNER_ARM)
            return checks_owner_scopes(c, ct, types).first;
    return (struct u32_u8_pair_types_scope_map){};
}

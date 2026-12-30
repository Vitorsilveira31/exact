// contract/types/src/records.rs
#include "types.h"

enum : size_t { INDEXED_SHAPE_FIELDS = 16 };
static const struct slice COMPILER_RECORDS_1[] = {
    TEXT("MediaMetadata"), TEXT("TextDecorations"), TEXT("TextDecorationSpan"), TEXT("AtomFace"),
    TEXT("DOMRect"),       TEXT("Picked"),          TEXT("ToggleEvent"),
};
const struct slice_list COMPILER_RECORDS = {(void *)COMPILER_RECORDS_1, 7, 0};

static bool records_is_bind_param(const struct expr *expr);
static bool records_check_named_fields(struct slice shape, struct expr_list args,
                                       const struct types_scope *scope, const struct types_shapes *shapes,
                                       struct fields mode, struct bool_list *out, struct type_error *error);

// `Shapes::map[shape]`, which the checker indexes only for shapes it has declared.
static struct slice_types_ty_pair_list records_shape_fields(const struct types_shapes *shapes,
                                                            struct slice shape) {
    const struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(shapes->map, shape);
    if (!fields)
        UNREACHABLE("shape has no fields");
    return *fields;
}

// records.rs:31-61
struct slice_size_map *records_field_index(const struct types_shapes *shapes, struct slice shape,
                                           struct slice_types_ty_pair_list fields) {
    struct size_slice_size_map_shared_pair *cached =
        slice_size_slice_size_map_shared_pair_map_get(shapes->field_indexes->by_shape, shape);
    if (cached && cached->first == fields.count)
        return cached->second;
    struct slice_size_map built = {};
    for (uint32_t i = 0; i < fields.count; i++)
        if (!slice_size_map_has(built, fields.at[i].first))
            slice_size_map_put(&built, fields.at[i].first, i);
    struct slice_size_map *index = BOX(built);
    slice_size_slice_size_map_shared_pair_map_put(
        &shapes->field_indexes->by_shape, shape,
        (struct size_slice_size_map_shared_pair){fields.count, index});
    return index;
}

// records.rs:64-81
struct size_types_ty_ref_pair_option records_field(const struct types_shapes *shapes, struct slice shape,
                                                   struct slice name) {
    const struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(shapes->map, shape);
    if (!fields)
        return (struct size_types_ty_ref_pair_option){};
    if (fields->count < INDEXED_SHAPE_FIELDS) {
        for (uint32_t i = 0; i < fields->count; i++)
            if (slice_equal(fields->at[i].first, name))
                return (struct size_types_ty_ref_pair_option){true, {i, &fields->at[i].second}};
        return (struct size_types_ty_ref_pair_option){};
    }
    size_t *i = slice_size_map_get(*records_field_index(shapes, shape, *fields), name);
    if (!i || *i >= fields->count)
        return (struct size_types_ty_ref_pair_option){};
    return (struct size_types_ty_ref_pair_option){true, {*i, &fields->at[*i].second}};
}

// records.rs:96-99
bool records_is_record_call(struct slice name, const struct types_shapes *shapes) {
    return (slice_set_has(shapes->declared, name) || slice_list_has(COMPILER_RECORDS, name))
           && !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name);
}

// records.rs:104-114
bool records_builds_record(struct slice name, struct expr_list args, struct syntax_span span,
                           const struct types_scope *scope, const struct types_shapes *shapes) {
    if (!records_is_record_call(name, shapes))
        return false;
    if (args.count > 0 && records_constructs(name, args, shapes))
        return true;
    return !types_scope_call_binding(scope, name, span, shapes).some;
}

// records.rs:118-121
bool records_constructs(struct slice name, struct expr_list args, const struct types_shapes *shapes) {
    return records_is_record_call(name, shapes)
           && (slice_set_has(shapes->declared, name)
               || (args.count > 0 && args.at[0].kind == EXPR_NAMED_ARG));
}

// records.rs:134-139
struct slice_option types_shapes_record_update_shape(const struct types_shapes *self,
                                                     struct syntax_span span) {
    const struct slice *shape = syntax_span_slice_map_get(self->record_updates->by_span, span);
    return shape ? (struct slice_option){true, *shape} : (struct slice_option){};
}

// records.rs:143-145
const struct expr *records_base(struct expr_list args) {
    if (args.count == 0 || args.at[0].kind == EXPR_NAMED_ARG)
        return nullptr;
    return args.at;
}

// records.rs:147-149
static bool records_is_bind_param(const struct expr *expr) {
    return expr->kind == EXPR_IDENT && slice_starts(expr->ident.name, EXPR_BIND_PARAM);
}

// records.rs:154-207
bool records_infer_record_update(const struct expr *base_expr, struct expr_list fields,
                                 struct syntax_span span, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct types_ty *out,
                                 struct type_error *error) {
    struct types_ty base_ty;
    TRY(inference_infer(base_expr, scope, shapes, &base_ty, error));
    if (base_ty.kind == TYPES_TY_UNKNOWN) {
        *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        return true;
    }
    if (base_ty.kind == TYPES_TY_OPTION && fields.count == 1 && fields.at[0].kind == EXPR_NAMED_ARG
        && records_is_bind_param(fields.at[0].named_arg.value))
        return sink_err(TEXT("type-record-base"),
                        format("Cannot update a field of `{}` directly. Write an explicit setter and match "
                               "the option to handle `none`",
                               types_ty_text(&base_ty)),
                        expr_span(base_expr), error);
    if (base_ty.kind != TYPES_TY_RECORD)
        return sink_err(TEXT("type-record-base"),
                        format("`with {{ … }}` updates a record value, given `{}`", types_ty_text(&base_ty)),
                        expr_span(base_expr), error);
    struct slice shape = base_ty.record;
    if (!records_is_record_call(shape, shapes))
        return sink_err(
            TEXT("type-record-base"),
            format("`{}` is a compiler-owned record and cannot be updated with `with {{ … }}`", shape),
            expr_span(base_expr), error);
    struct slice *prev = syntax_span_slice_map_get(shapes->record_updates->by_span, span);
    if (!prev) {
        syntax_span_slice_map_put(&shapes->record_updates->by_span, span, shape);
    } else if (!slice_equal(*prev, shape)) {
        return sink_err(
            TEXT("type-record-base"),
            format("`with {{ … }}` updates `{}` in one use and `{}` in another: declare the prop's type",
                   *prev, shape),
            span, error);
    }
    struct bool_list given = {};
    TRY(records_check_named_fields(shape, fields, scope, shapes, (struct fields){FIELDS_UPDATE}, &given,
                                   error));
    *out = (struct types_ty){.kind = TYPES_TY_RECORD, .record = shape};
    return true;
}

// records.rs:211-219
bool records_infer_record(struct slice shape, struct expr_list args, struct syntax_span span,
                          const struct types_scope *scope, const struct types_shapes *shapes,
                          struct types_ty *out, struct type_error *error) {
    return records_infer_fields(shape, args, span, scope, shapes, (struct fields){FIELDS_RECORD}, out, error);
}

// records.rs:231-297
bool records_infer_fields(struct slice shape, struct expr_list args, struct syntax_span span,
                          const struct types_scope *scope, const struct types_shapes *shapes,
                          struct fields mode, struct types_ty *out, struct type_error *error) {
    const struct expr *base = records_base(args);
    for (uint32_t i = base ? 1 : 0; i < args.count; i++)
        if (args.at[i].kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-record-base"),
                            format("`{}(…)` takes only `field=value` arguments", shape),
                            expr_span(&args.at[i]), error);
    if (mode.kind == FIELDS_RECORD && base) {
        struct types_ty ty;
        TRY(inference_infer(base, scope, shapes, &ty, error));
        if (!(ty.kind == TYPES_TY_RECORD && slice_equal(ty.record, shape)))
            return sink_err(TEXT("type-record-base"),
                            format("copying `{}` requires a base of type `{}`, given `{}`", shape, shape,
                                   types_ty_text(&ty)),
                            expr_span(base), error);
        struct bool_list given = {};
        TRY(records_check_named_fields(shape, SUBLIST(args, 1, args.count), scope, shapes,
                                       (struct fields){FIELDS_UPDATE}, &given, error));
        return sink_err(TEXT("type-legacy-record-copy"),
                        format("`{}(base, …)` was retired in Contract Slate: write `base with {{ field: "
                               "value, … }}` (or `base` directly when updating no fields)",
                               shape),
                        span, error);
    }
    struct bool_list given = {};
    TRY(records_check_named_fields(shape, args, scope, shapes, mode, &given, error));
    if (!base && mode.kind != FIELDS_SET && mode.kind != FIELDS_UPDATE) {
        struct slice_types_ty_pair_list fields = records_shape_fields(shapes, shape);
        struct slice_list missing = {};
        bool optional = mode.kind == FIELDS_RECORD;
        for (uint32_t i = 0; i < fields.count; i++) {
            if (given.at[i] || (mode.kind == FIELDS_ADD && slice_equal(mode.add, fields.at[i].first)))
                continue;
            PUSH(&missing, fields.at[i].first);
            optional &= fields.at[i].second.kind == TYPES_TY_OPTION;
        }
        if (missing.count) {
            struct slice names = format("`{}`", slice_join(missing, TEXT("`, `")));
            struct slice message;
            if (optional) {
                struct slice unknown = slice_join(missing, TEXT("=none, "));
                message = format("`{}(…)` is missing {}. For unknown values, add `{}=none`.", shape, names,
                                 unknown);
            } else if (mode.kind == FIELDS_RECORD) {
                message = format("{} {} missing from `{}(…)`. Supply fields with no declared default or use "
                                 "`base with {{ field: value }}` to copy the rest from `base`",
                                 names, missing.count == 1 ? TEXT("is") : TEXT("are"), shape);
            } else {
                message = format("supply {} in the `{}(…)` constructor", names, shape);
            }
            return sink_err(TEXT("type-record-missing"), message, span, error);
        }
    }
    *out = (struct types_ty){.kind = TYPES_TY_RECORD, .record = shape};
    return true;
}

// records.rs:299-394
static bool records_check_named_fields(struct slice shape, struct expr_list args,
                                       const struct types_scope *scope, const struct types_shapes *shapes,
                                       struct fields mode, struct bool_list *out, struct type_error *error) {
    struct slice_types_ty_pair_list fields = records_shape_fields(shapes, shape);
    const char *call = mode.kind == FIELDS_SET ? "set(…)" : mode.kind == FIELDS_UPDATE ? "with { … }" : "";
    bool has_call = mode.kind == FIELDS_SET || mode.kind == FIELDS_UPDATE;
    struct bool_list given = {};
    for (uint32_t i = 0; i < fields.count; i++)
        PUSH(&given, false);
    for (uint32_t i = 0; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        struct slice name = arg->named_arg.name;
        const struct expr *value = arg->named_arg.value;
        struct syntax_span at = arg->named_arg.span;
        if (mode.kind == FIELDS_ADD && slice_equal(mode.add, name))
            return sink_err(
                TEXT("type-write-add-key"),
                format("`add` generates `{}`; omit it from `{}(…)` or use `put` with the key", name, shape),
                at, error);
        if (mode.kind == FIELDS_SET && slice_equal(mode.set, name))
            return sink_err(TEXT("type-write-key-change"),
                            format("`set` cannot change the key `{}`; `remove` the row and write it again "
                                   "with `add` or `put`",
                                   name),
                            at, error);
        struct size_types_ty_ref_pair_option found = records_field(shapes, shape, name);
        if (!found.some) {
            struct slice_list names = {};
            for (uint32_t f = 0; f < fields.count; f++)
                PUSH(&names, fields.at[f].first);
            return sink_err(TEXT("type-record-unknown-field"),
                            format("`{}` has no field `{}`; its fields are {}", shape, name,
                                   slice_join(names, TEXT(", "))),
                            at, error);
        }
        size_t pos = found.value.first;
        if (given.at[pos]) {
            struct slice where_in = has_call ? format("`{}`", call) : format("`{}(…)`", shape);
            return sink_err(TEXT("type-record-duplicate"),
                            format("`{}` is given twice in {}", name, where_in), at, error);
        }
        given.at[pos] = true;
        struct types_ty t;
        TRY(inference_infer(value, scope, shapes, &t, error));
        const struct types_ty *want = found.value.second;
        if (!enums_accepts_expr(want, value, &t, scope, shapes)) {
            struct slice message = format("field `{}` of `{}` is `{}`, given `{}`", name, shape,
                                          types_ty_text(want), types_ty_text(&t));
            if (records_is_bind_param(value))
                message = format("{}. Replace `bind=` with the value and an explicit setter", message);
            return sink_err(TEXT("type-argument"), message, expr_span(value), error);
        }
    }
    *out = given;
    return true;
}

static int field_by_name(const void *a, const void *b) {
    const struct slice_types_ty_pair *x = a, *y = b;
    return slice_compare(x->first, y->first);
}

// The fields of a shape sorted by name, as `fields(name)` in `nominal`.
static struct slice_types_ty_pair_list nominal_fields(const struct types_shapes *shapes, struct slice name) {
    const struct slice_types_ty_pair_list *found = slice_slice_types_ty_pair_list_map_get(shapes->map, name);
    struct slice_types_ty_pair_list fields = found ? COPY(*found) : (struct slice_types_ty_pair_list){};
    SORT(&fields, field_by_name);
    return fields;
}

static struct bool_option nominal_declared_here(const struct ast_file *file, struct slice name,
                                                uint32_t source_id) {
    EACH (s, file->shapes)
        if (slice_equal(s->name, name))
            return (struct bool_option){true, s->span.source_id == source_id};
    return (struct bool_option){};
}

// records.rs:399-440
void records_nominal(struct type_error *e, const struct types_shapes *shapes, const struct ast_file *file) {
    struct slice_list named = {};
    struct slice_list quoted = slice_split(e->message, TEXT("`"));
    for (uint32_t q = 1; q < quoted.count; q += 2) {
        struct slice text = quoted.at[q];
        for (uint32_t start = 0, end = 0; end <= text.length; end++) {
            if (end < text.length
                && (is_ascii_alphanumeric((unsigned char)text.at[end]) || text.at[end] == '_'))
                continue;
            struct slice word = slice_range(text, start, end);
            start = end + 1;
            if (slice_set_has(shapes->declared, word) && !slice_list_has(named, word))
                PUSH(&named, word);
        }
    }
    struct slice a = {}, b = {};
    bool found = false;
    for (uint32_t i = 0; i < named.count && !found; i++)
        for (uint32_t j = i + 1; j < named.count && !found; j++)
            if (slice_types_ty_pair_list_equal(nominal_fields(shapes, named.at[i]),
                                               nominal_fields(shapes, named.at[j]))) {
                a = named.at[i];
                b = named.at[j];
                found = true;
            }
    if (!found)
        return;
    struct bool_option here_a = nominal_declared_here(file, a, e->span.source_id);
    struct bool_option here_b = nominal_declared_here(file, b, e->span.source_id);
    struct slice edit = TEXT("declare it once, in a file both use, and `use` it in the other");
    if (here_a.some && here_b.some && here_a.value != here_b.value) {
        if (!here_a.value)
            edit = format("write `{}` for `{}`, naming `{}` in the `use` of the file that declares it, and "
                          "delete `type {}`",
                          a, b, a, b);
        else
            edit = format("write `{}` for `{}`, naming `{}` in the `use` of the file that declares it, and "
                          "delete `type {}`",
                          b, a, b, a);
    }
    e->message =
        format("{}; `{}` and `{}` have the same fields, but a shape matches only itself, by name: {}",
               e->message, a, b, edit);
}

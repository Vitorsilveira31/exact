// contract/types/src/geometry.rs
#include "types.h"

static bool geometry_data_selector(struct slice selector);

// What `scrollMetrics` answers: the numbers of a `scroll` event, in its order.
static const struct slice METRIC_NAMES[] = {
    TEXT("scrollLeft"),   TEXT("scrollTop"),   TEXT("scrollWidth"),
    TEXT("scrollHeight"), TEXT("clientWidth"), TEXT("clientHeight"),
};

static bool geometry_own_type(const struct types_shapes *shapes, struct slice name) {
    return slice_set_has(shapes->declared, name)
           || !slice_slice_types_ty_pair_list_map_has(shapes->map, name);
}

static bool geometry_duplicate(enum stdlib f, struct slice shape, struct syntax_span span,
                               struct type_error *error) {
    return sink_err(TEXT("type-duplicate-shape"),
                    format("`{}` answers the compiler's shape `{}`; name the app's type another way",
                           stdlib_name(f), shape),
                    span, error);
}

// geometry.rs:25-31
bool geometry_declares(const struct ast_file *file, struct slice name) {
    EACH (s, file->shapes)
        if (slice_equal(s->name, name))
            return true;
    EACH (e, file->enums)
        if (slice_equal(e->name, name))
            return true;
    struct data_decl_list decls = ast_file_data_decls(file);
    EACH (d, decls)
        if (slice_equal(d->name, name))
            return true;
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    if (vnext)
        EACH (e, vnext->enum_vocabs)
            if (slice_equal(e->key, name))
                return true;
    return false;
}

// geometry.rs:34-40
void geometry_declare_grapheme(const struct ast_file *file, struct types_shapes *shapes) {
    if (geometry_declares(file, GRAPHEME))
        return;
    struct slice_types_ty_pair_list fields = {};
    PUSH(&fields, {TEXT("segment"), {.kind = TYPES_TY_STRING}});
    PUSH(&fields, {TEXT("index"), {.kind = TYPES_TY_NUMBER}});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, GRAPHEME, fields);
}

// geometry.rs:44-69
void geometry_declare(const struct ast_file *file, struct types_shapes *shapes) {
    struct slice_types_ty_pair_list geometry = {};
    PUSH(&geometry, {TEXT("x"), {.kind = TYPES_TY_NUMBER}});
    PUSH(&geometry, {TEXT("y"), {.kind = TYPES_TY_NUMBER}});
    PUSH(&geometry, {TEXT("width"), {.kind = TYPES_TY_NUMBER}});
    PUSH(&geometry, {TEXT("height"), {.kind = TYPES_TY_NUMBER}});
    PUSH(&geometry, {TEXT("provisional"), {.kind = TYPES_TY_BOOL}});
    PUSH(&geometry, {TEXT("unavailable"), {.kind = TYPES_TY_BOOL}});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("Geometry"), geometry);
    if (geometry_declares(file, GEOMETRY_METRICS))
        return;
    struct slice_types_ty_pair_list metrics = {};
    for (size_t i = 0; i < sizeof METRIC_NAMES / sizeof *METRIC_NAMES; i++)
        PUSH(&metrics, {METRIC_NAMES[i], {.kind = TYPES_TY_NUMBER}});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, GEOMETRY_METRICS, metrics);
}

// geometry.rs:72-154
bool geometry_check_call(enum stdlib f, struct expr_list args, const struct types_scope *scope,
                         const struct types_shapes *shapes, struct syntax_span span,
                         struct type_error *error) {
    if (f == STDLIB_GRAPHEMES && geometry_own_type(shapes, GRAPHEME))
        return geometry_duplicate(f, GRAPHEME, span, error);
    switch (f) {
    case STDLIB_FRAME:
    case STDLIB_RANGE_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_ELEMENT_FROM_POINT:
    case STDLIB_ELEMENTS_FROM_POINT:
    case STDLIB_QUERY_SELECTOR_ALL:
    case STDLIB_SCROLL_METRICS:
    case STDLIB_LANG_OF:
        break;
    default:
        return true;
    }
    if (f == STDLIB_SCROLL_METRICS && !types_scope_in_action(scope))
        return sink_err(
            TEXT("type-geometry-outside-action"),
            TEXT("`scrollMetrics` reads a scroller, which only an action may do. Read it in an action; use "
                 "`scroll=` to follow the position"),
            span, error);
    if (f == STDLIB_SCROLL_METRICS && geometry_own_type(shapes, GEOMETRY_METRICS))
        return geometry_duplicate(f, GEOMETRY_METRICS, span, error);
    if (f == STDLIB_LANG_OF && !types_scope_in_action(scope))
        return sink_err(
            TEXT("type-geometry-outside-action"),
            TEXT("`langOf` reads the elements on the screen, which only an action may do. Read it in an "
                 "action and keep the answer in state"),
            span, error);
    if (!types_scope_in_action(scope))
        return sink_err(
            TEXT("type-geometry-outside-action"),
            format("`{}` reads layout, which only an action may do: a derive, a view or a `fn` that read "
                   "it would feed layout back into the tree it lays out",
                   stdlib_name(f)),
            span, error);
    if (f == STDLIB_MEASURE && args.count && args.at[0].kind != EXPR_STR)
        return sink_err(
            TEXT("type-measure-literal-id"),
            TEXT("`measure`'s id is written as a string literal: the runner answers it before the action "
                 "runs"),
            expr_span(&args.at[0]), error);
    if (f == STDLIB_QUERY_SELECTOR_ALL && args.count && args.at[0].kind == EXPR_STR
        && !geometry_data_selector(args.at[0].str.text))
        return sink_err(TEXT("type-data-selector"),
                        TEXT("`querySelectorAll` accepts only `[data-word~=\"value\"]`"), args.at[0].str.span,
                        error);
    return true;
}

// geometry.rs:156-174
static bool geometry_data_selector(struct slice selector) {
    struct slice rest, word, value;
    if (!slice_strip_prefix(selector, TEXT("[data-"), &rest))
        return false;
    if (!slice_split_once(rest, TEXT("~=\""), &word, &value))
        return false;
    if (!slice_strip_suffix(value, TEXT("\"]"), &value))
        return false;
    if (!word.length)
        return false;
    struct slice_list parts = slice_split(word, TEXT("-"));
    EACH (part, parts) {
        if (!part->length || part->at[0] < 'a' || part->at[0] > 'z')
            return false;
        for (uint32_t i = 1; i < part->length; i++) {
            char c = part->at[i];
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
                return false;
        }
    }
    if (!value.length)
        return false;
    for (uint32_t i = 0; i < value.length; i++) {
        char c = value.at[i];
        if (c == '"' || c == '\\' || c == '\n' || c == '\r')
            return false;
    }
    return true;
}

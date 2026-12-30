// contract/syntax/src/normalize_vnext/view.rs
#include "../syntax.h"

static const struct slice WITH_STYLE_ALLOWED_1[] = {
    TEXT("color"),        TEXT("font-size"),   TEXT("font-weight"),    TEXT("font-family"),
    TEXT("font-style"),   TEXT("line-height"), TEXT("letter-spacing"), TEXT("text-align"),
    TEXT("color-scheme"), TEXT("direction"),   TEXT("accent-color"),
};
static const struct slice_list WITH_STYLE_ALLOWED = {(void *)WITH_STYLE_ALLOWED_1, 11, 0};
static const struct slice STYLE_SHORTHANDS_1[] = {
    TEXT("-exact-hit-slop"),
    TEXT("-exact-safe-area-padding"),
    TEXT("-exact-scroll-edge-effect"),
    TEXT("-webkit-text-stroke"),
    TEXT("animation"),
    TEXT("border"),
    TEXT("border-bottom"),
    TEXT("border-color"),
    TEXT("border-left"),
    TEXT("border-radius"),
    TEXT("border-right"),
    TEXT("border-style"),
    TEXT("border-top"),
    TEXT("border-width"),
    TEXT("column-rule"),
    TEXT("columns"),
    TEXT("flex"),
    TEXT("font"),
    TEXT("gap"),
    TEXT("inset"),
    TEXT("margin"),
    TEXT("margin-block"),
    TEXT("margin-inline"),
    TEXT("marker"),
    TEXT("outline"),
    TEXT("overflow"),
    TEXT("overscroll-behavior"),
    TEXT("padding"),
    TEXT("padding-block"),
    TEXT("padding-inline"),
    TEXT("rotate"),
    TEXT("scroll-margin"),
    TEXT("scroll-padding"),
    TEXT("scroll-timeline"),
    TEXT("text-box"),
    TEXT("text-decoration"),
    TEXT("text-wrap"),
    TEXT("translate"),
    TEXT("vertical-align"),
    TEXT("view-timeline"),
};
const struct slice_list STYLE_SHORTHANDS = {(void *)STYLE_SHORTHANDS_1, 40, 0};
static const struct slice STYLE_PROPS_1[] = {TEXT("backgroundMaterial"), TEXT("buttonStyle"),
                                             TEXT("glassGroup"), TEXT("listStyle")};
const struct slice_list STYLE_PROPS = {(void *)STYLE_PROPS_1, 4, 0};

static bool view_can_be_absent(const struct expr *value);
static bool view_is_host_look(struct slice attr_name);
static bool view_expand_style_list_attrs(struct slice tag, struct ast_attr_list attrs,
                                         struct slice_style_decl_map styles, struct ast_attr_list *out,
                                         struct syntax_error *error);
static struct slice_expr_map view_effective_host_looks(struct ast_attr_list base, struct ast_attr_list extra);
static bool view_err(struct slice id, struct slice message, struct syntax_span span,
                     struct syntax_error *error);
static const struct ast_attr *view_find_attr(struct ast_attr_list list, struct slice name);
static const struct ast_attr *view_rfind_attr(struct ast_attr_list list, struct slice name);
static const struct ast_attr *view_rfind_outliving(struct ast_attr_list kept, struct slice name);
static bool view_is_plain_row(const struct ast_attr *row);
static bool view_keeps_row(const struct ast_attr *row, struct ast_attr_list explicit_attrs);
static bool view_look_differs(struct slice_expr_map yes, struct slice_expr_map no, struct slice key);
static struct slice_option view_differing_look(struct slice_expr_map yes, struct slice_expr_map no);
static struct expr view_fallback(const struct ast_attr *prev, struct ast_attr_list kept, struct slice name,
                                 struct syntax_span span);
static struct expr view_ternary(const struct expr *cond, struct expr yes, struct expr no,
                                struct syntax_span span);
static void view_clear_span(void *context, struct syntax_span *span);

// view.rs:87-101
// Whether `value` could be `none`, as far as its form tells.
static bool view_can_be_absent(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
    case EXPR_NUMBER:
    case EXPR_BOOL:
    case EXPR_TEMPLATE:
    case EXPR_UNARY:
    case EXPR_BINARY:
    case EXPR_SOME:
        return false;
    case EXPR_TERNARY:
        return view_can_be_absent(value->ternary.yes) || view_can_be_absent(value->ternary.no);
    case EXPR_MATCH:
        return view_can_be_absent(value->match.some) || view_can_be_absent(value->match.none);
    case EXPR_LET:
        return view_can_be_absent(value->let.body);
    default:
        return true;
    }
}

// view.rs:105-112
bool view_outlives_condition(const struct ast_attr *row) {
    if (slice_in(row->name, "background-color", "box-sizing", "color"))
        return row->value.kind == EXPR_STR;
    if (slice_in(row->name, "height", "max-height", "max-width", "min-height", "min-width", "opacity",
                 "width"))
        return row->value.kind == EXPR_NUMBER;
    return false;
}

// view.rs:117-135
struct ast_attr_list view_rows_to_keep(struct slice tag, struct ast_attr_list attrs,
                                       struct slice_style_decl_map styles) {
    const struct ast_attr *cls = view_find_attr(attrs, TEXT("class"));
    if (!cls || cls->value.kind != EXPR_IDENT)
        return (struct ast_attr_list){};
    const struct style_decl *style = slice_style_decl_map_get(styles, cls->value.ident.name);
    if (!style || style->params.count || slice_contains(tag, TEXT("-")))
        return (struct ast_attr_list){};
    EACH (row, style->attrs)
        if (!view_is_plain_row(row))
            return (struct ast_attr_list){};
    return style->attrs;
}

// view.rs:137-139
static bool view_is_host_look(struct slice attr_name) {
    struct slice_slice_pair_option state = state_of(attr_name);
    return state.some
           && (slice_is(state.value.first, "hover") || slice_is(state.value.first, "focus-visible"));
}

// view.rs:143-150
bool view_normalize_view_nodes(struct ast_node_list nodes, struct slice_style_decl_map styles,
                               struct ast_node_list *out, struct syntax_error *error) {
    *out = ast_node_list_clone(nodes);
    TRY(view_normalize(out, styles, error));
    return true;
}

// view.rs:154-218
bool view_normalize(struct ast_node_list *nodes, struct slice_style_decl_map styles,
                    struct syntax_error *error) {
    RETAIN(node, nodes, node->kind != AST_NODE_EMPTY);
    EACH (node, *nodes) {
        switch (node->kind) {
        case AST_NODE_WITH_STYLE:
            EACH (a, node->with_style.attrs)
                if (!slice_list_has(WITH_STYLE_ALLOWED, a->name))
                    return view_err(
                        TEXT("syntax-with-style-non-inherited"),
                        format("`with style(...)` only admits inherited/contextual properties ({}); "
                               "`{}` is a box property and must be set directly on an element or `style`",
                               slice_join(WITH_STYLE_ALLOWED, TEXT(", ")), a->name),
                        a->span, error);
            TRY(view_normalize(&node->with_style.body, styles, error));
            break;
        case AST_NODE_ELEMENT: {
            struct ast_attr_list taken = TAKE(&node->element.attrs);
            struct ast_attr_list expanded = {};
            TRY(view_expand_style_list_attrs(node->element.tag, taken, styles, &expanded, error));
            bool has_section = false;
            EACH (ch, node->element.children)
                has_section |= ch->kind == AST_NODE_SECTION;
            if (slice_is(node->element.tag, "list") && has_section) {
                struct ast_node_list children = TAKE(&node->element.children);
                struct ast_node lowered = {};
                TRY(view_lower_list_sections(expanded, children, node->element.span, node->element.instance,
                                             styles, &lowered, error));
                *node = lowered;
            } else {
                node->element.attrs = expanded;
                TRY(view_normalize(&node->element.children, styles, error));
            }
            break;
        }
        case AST_NODE_USE:
            TRY(view_normalize(&node->use.children, styles, error));
            break;
        case AST_NODE_EACH:
            TRY(view_normalize(&node->each.body, styles, error));
            break;
        case AST_NODE_LET:
            TRY(view_normalize(&node->let.body, styles, error));
            break;
        case AST_NODE_SECTION:
            TRY(view_normalize(&node->section.body, styles, error));
            break;
        case AST_NODE_WHEN:
            TRY(view_normalize(&node->when.then, styles, error));
            TRY(view_normalize(&node->when.otherwise, styles, error));
            break;
        case AST_NODE_MATCH:
            TRY(view_normalize(&node->match.some.second, styles, error));
            TRY(view_normalize(&node->match.none, styles, error));
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms)
                TRY(view_normalize(&arm->body, styles, error));
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
        case AST_NODE_EMPTY:
            break;
        }
    }
    return true;
}

// view.rs:223-304
// Expand `style=[base, cond ? active : none, chip(active)]` into merged node attributes,
// preserving leading static `class=Base` (`Origin::Class`), folding runner-evaluated states, and
// refusing differing conditional host-look rows (`lower-style-conditional-look`).
static bool view_expand_style_list_attrs(struct slice tag, struct ast_attr_list attrs,
                                         struct slice_style_decl_map styles, struct ast_attr_list *out,
                                         struct syntax_error *error) {
    uint32_t pos = 0;
    while (pos < attrs.count && !slice_equal(attrs.at[pos].name, STYLE_LIST_ATTR))
        pos++;
    if (pos == attrs.count) {
        *out = attrs;
        return true;
    }
    struct ast_attr style_attr = attrs.at[pos];
    REMOVE(&attrs, pos, 1);
    struct expr single = style_attr.value;
    struct expr_list items =
        style_attr.value.kind == EXPR_LIST ? style_attr.value.list.items : (struct expr_list){&single, 1, 1};

    struct ast_attr_list explicit_attrs = attrs;
    bool has_explicit_class = view_find_attr(explicit_attrs, TEXT("class")) != nullptr;
    struct ast_attr_list kept = view_rows_to_keep(tag, explicit_attrs, styles);

    // Preserve a leading static style as `class=Base` (`Origin::Class`, `P19`).
    bool has_static = false;
    struct ast_attr static_class = {};
    struct ast_attr_list prior = {};
    uint32_t start = 0;
    if (!has_explicit_class && items.count && items.at[0].kind == EXPR_IDENT) {
        struct slice name = items.at[0].ident.name;
        const struct style_decl *decl = slice_style_decl_map_get(styles, name);
        if (decl && !decl->params.count) {
            struct expr class_value = {EXPR_IDENT, .ident = {name, items.at[0].ident.span}};
            has_static = true;
            static_class = (struct ast_attr){
                .name = TEXT("class"), .value = class_value, .span = style_attr.span, .written = true};
            prior = ast_attr_list_clone(decl->attrs);
            start = 1;
        }
    }

    // Fast path: single static `style=[Card]` -> `class=Card` only.
    if (has_static && start == items.count) {
        struct ast_attr_list result = {};
        PUSH(&result, static_class);
        EXTEND(&result, explicit_attrs);
        *out = result;
        return true;
    }

    struct ast_attr_list overrides = {};
    for (uint32_t i = start; i < items.count; i++) {
        struct ast_attr_list rows = {};
        TRY(view_resolve_style_item(&items.at[i], prior, kept, styles, &rows, error));
        // Track only rows that actually differ from `prior` when a `static_class` prefix carries `prior`.
        if (has_static) {
            EACH (row, rows) {
                const struct ast_attr *prior_row = view_rfind_attr(prior, row->name);
                bool unchanged_from_base = prior_row && expr_equal(&prior_row->value, &row->value);
                if (!unchanged_from_base) {
                    struct ast_attr_list single_row = {row, 1, 1};
                    overrides = normalize_vnext_merge_attrs(overrides, single_row);
                }
            }
            prior = normalize_vnext_merge_attrs(prior, rows);
        } else {
            prior = normalize_vnext_merge_attrs(prior, rows);
            overrides = ast_attr_list_clone(prior);
        }
    }

    // Types are not known yet. Where the element's own value can be absent, keep the list's
    // row before it; lowering takes the last one present.
    struct ast_attr_list result = {};
    if (has_static)
        PUSH(&result, static_class);
    EACH (row, overrides)
        if (view_keeps_row(row, explicit_attrs))
            PUSH(&result, ast_attr_clone(row));
    struct ast_attr_list merged = normalize_vnext_merge_attrs(overrides, explicit_attrs);
    EXTEND(&result, merged);
    *out = result;
    return true;
}

// view.rs:308-318
// The host looks `extra` leaves over `base`, without spans: two looks match by what they write,
// wherever each is written.
static struct slice_expr_map view_effective_host_looks(struct ast_attr_list base,
                                                       struct ast_attr_list extra) {
    struct ast_attr_list merged = normalize_vnext_merge_attrs(base, extra);
    struct slice_expr_map out = {};
    EACH (a, merged) {
        if (view_is_host_look(a->name)) {
            // The merged rows share their values with `base` and `extra`, so clear a copy.
            struct expr value = expr_clone(&a->value);
            expr_visit_spans(&value, view_clear_span, nullptr);
            slice_expr_map_put(&out, a->name, value);
        }
    }
    return out;
}

// view.rs:320-505
bool view_resolve_style_item(const struct expr *expr, struct ast_attr_list prior, struct ast_attr_list kept,
                             struct slice_style_decl_map styles, struct ast_attr_list *out,
                             struct syntax_error *error) {
    switch (expr->kind) {
    case EXPR_NONE:
        *out = (struct ast_attr_list){};
        return true;
    case EXPR_IDENT: {
        struct slice name = expr->ident.name;
        struct syntax_span span = expr->ident.span;
        const struct style_decl *decl = slice_style_decl_map_get(styles, name);
        if (!decl)
            return view_err(TEXT("syntax-unknown-style"), format("unknown style `{}`", name), span, error);
        if (decl->params.count)
            return view_err(TEXT("syntax-style-args"),
                            format("parameterized style `{}` requires arguments: `{}(...)`", name, name),
                            span, error);
        *out = ast_attr_list_clone(decl->attrs);
        return true;
    }
    case EXPR_CALL: {
        struct slice name = expr->call.name;
        struct syntax_span span = expr->call.span;
        const struct expr_list args = expr->call.args;
        const struct style_decl *decl = slice_style_decl_map_get(styles, name);
        if (!decl)
            return view_err(TEXT("syntax-unknown-style"), format("unknown parameterized style `{}`", name),
                            span, error);
        if (!decl->params.count)
            return view_err(TEXT("syntax-style-args"),
                            format("style `{}` takes no parameters: write `{}` without `()`", name, name),
                            span, error);
        if (args.count != decl->params.count)
            return view_err(
                TEXT("syntax-style-args"),
                format("style `{}` expects {} argument(s), found {}", name, decl->params.count, args.count),
                span, error);
        // Parameter bindings nest. Rename only in the style body so that another
        // argument still reads the caller's value under the original name.
        struct slice_slice_map names = {};
        for (uint32_t i = 0; i < decl->params.count; i++) {
            const struct syntax_ast_param *p = &decl->params.at[i];
            bool mentioned = false;
            for (uint32_t j = 0; j < args.count && !mentioned; j++)
                mentioned = j != i && view_expr_mentions_free(&args.at[j], p->name);
            if (mentioned)
                slice_slice_map_put(&names, p->name, format("@arg:{}", p->name));
        }
        struct ast_attr_list rows = rename_renamed_values(decl->attrs, names);
        for (uint32_t i = decl->params.count; i-- > 0;) {
            const struct syntax_ast_param *p = &decl->params.at[i];
            const struct slice *renamed = slice_slice_map_get(names, p->name);
            struct slice bind = renamed ? *renamed : p->name;
            struct expr bound = expr_clone(&args.at[i]);
            if (p->ty.some)
                bound = (struct expr){EXPR_TYPED, .typed = {BOX(bound), type_expr_clone(&p->ty.value), span}};
            EACH (r, rows)
                view_wrap_let_in_expr(&r->value, bind, &bound, p->span);
        }
        *out = rows;
        return true;
    }
    case EXPR_TERNARY: {
        const struct expr *cond = expr->ternary.condition;
        struct syntax_span span = expr->ternary.span;
        struct ast_attr_list yes_rows = {};
        struct ast_attr_list no_rows = {};
        TRY(view_resolve_style_item(expr->ternary.yes, prior, kept, styles, &yes_rows, error));
        TRY(view_resolve_style_item(expr->ternary.no, prior, kept, styles, &no_rows, error));

        // Compare effective merged host-look rows (`:hover`, `:focus-visible`) including
        // any leading static prefix styles (`LLP 1223.001` D2).
        struct slice_expr_map yes_looks = view_effective_host_looks(prior, yes_rows);
        struct slice_expr_map no_looks = view_effective_host_looks(prior, no_rows);
        struct slice_option diff_key = view_differing_look(yes_looks, no_looks);
        if (diff_key.some)
            return view_err(TEXT("lower-style-conditional-look"),
                            format("conditional `style=[...]` branches differ on host-literal look `{}`: "
                                   "`:hover` and `:focus-visible` rows must match across both branches",
                                   diff_key.value),
                            span, error);

        struct slice_set names = {};
        EACH (r, yes_rows)
            slice_set_add(&names, r->name);
        EACH (r, no_rows)
            slice_set_add(&names, r->name);
        struct ast_attr_list merged = {};
        EACH (name, names) {
            const struct ast_attr *a = view_rfind_attr(yes_rows, *name);
            const struct ast_attr *b = view_rfind_attr(no_rows, *name);
            const struct ast_attr *prev = view_rfind_attr(prior, *name);
            if (view_is_host_look(*name)) {
                // Already proved identical in effective merged looks above; keep static value.
                const struct ast_attr *chosen = a ? a : b;
                if (chosen)
                    PUSH(&merged, ast_attr_clone(chosen));
                continue;
            }
            struct expr value = {};
            struct syntax_span sp = {};
            if (a && b) {
                if (expr_equal(&a->value, &b->value)) {
                    value = expr_clone(&a->value);
                    sp = a->span;
                } else {
                    value = view_ternary(cond, expr_clone(&a->value), expr_clone(&b->value), span);
                    sp = span;
                }
            } else if (a) {
                if (prev && expr_equal(&prev->value, &a->value))
                    value = expr_clone(&a->value);
                else
                    value = view_ternary(cond, expr_clone(&a->value), view_fallback(prev, kept, *name, span),
                                         span);
                sp = a->span;
            } else if (b) {
                if (prev && expr_equal(&prev->value, &b->value))
                    value = expr_clone(&b->value);
                else
                    value = view_ternary(cond, view_fallback(prev, kept, *name, span), expr_clone(&b->value),
                                         span);
                sp = b->span;
            } else {
                continue;
            }
            struct ast_attr row = {.name = *name, .value = value, .span = sp, .written = true};
            PUSH(&merged, row);
        }
        *out = merged;
        return true;
    }
    default:
        return view_err(
            TEXT("syntax-style-item"),
            TEXT("expected a style name, `style(args...)`, `cond ? a : b`, or `none` inside `style=[...]`"),
            expr_span(expr), error);
    }
}

// Helpers for the functions above.

static bool view_err(struct slice id, struct slice message, struct syntax_span span,
                     struct syntax_error *error) {
    *error = (struct syntax_error){id, message, span};
    return false;
}

static const struct ast_attr *view_find_attr(struct ast_attr_list list, struct slice name) {
    EACH (attr, list)
        if (slice_equal(attr->name, name))
            return attr;
    return nullptr;
}

static const struct ast_attr *view_rfind_attr(struct ast_attr_list list, struct slice name) {
    EACH_BACK (attr, list)
        if (slice_equal(attr->name, name))
            return attr;
    return nullptr;
}

static const struct ast_attr *view_rfind_outliving(struct ast_attr_list kept, struct slice name) {
    EACH_BACK (attr, kept)
        if (slice_equal(attr->name, name) && view_outlives_condition(attr))
            return attr;
    return nullptr;
}

static bool view_is_plain_row(const struct ast_attr *row) {
    return !slice_starts(row->name, TEXT(":")) && !slice_list_has(STYLE_SHORTHANDS, row->name);
}

static bool view_keeps_row(const struct ast_attr *row, struct ast_attr_list explicit_attrs) {
    const struct ast_attr *own = view_find_attr(explicit_attrs, row->name);
    return !slice_list_has(STYLE_PROPS, row->name) && own != nullptr && view_can_be_absent(&own->value);
}

// Whether the two looks hold different values under `key`, or only one of them holds it.
static bool view_look_differs(struct slice_expr_map yes, struct slice_expr_map no, struct slice key) {
    const struct expr *a = slice_expr_map_get(yes, key);
    const struct expr *b = slice_expr_map_get(no, key);
    if (!a || !b)
        return a != b;
    return !expr_equal(a, b);
}

// The first look, in the order of `yes` and then `no`, that the two do not agree on.
static struct slice_option view_differing_look(struct slice_expr_map yes, struct slice_expr_map no) {
    EACH (e, yes)
        if (view_look_differs(yes, no, e->key))
            return (struct slice_option){true, e->key};
    EACH (e, no)
        if (view_look_differs(yes, no, e->key))
            return (struct slice_option){true, e->key};
    return (struct slice_option){};
}

static struct expr view_fallback(const struct ast_attr *prev, struct ast_attr_list kept, struct slice name,
                                 struct syntax_span span) {
    if (prev)
        return expr_clone(&prev->value);
    const struct ast_attr *row = view_rfind_outliving(kept, name);
    if (row)
        return expr_clone(&row->value);
    return (struct expr){EXPR_NONE, .none = span};
}

static struct expr view_ternary(const struct expr *cond, struct expr yes, struct expr no,
                                struct syntax_span span) {
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(cond)), BOX(yes), BOX(no), span}};
}

static void view_clear_span(void *context, struct syntax_span *span) {
    (void)context;
    *span = (struct syntax_span){};
}

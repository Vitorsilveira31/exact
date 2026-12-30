// contract/lower/src/swipe_rows.rs
#include "lower.h"

static void swipe_rows_section_list(struct ast_attr_list all, struct ast_node_list children,
                                    struct syntax_span span, struct lower_error_list *out);
static void swipe_rows_walk_nodes(struct ast_node_list nodes, struct swipe_rows_walk w,
                                  struct style_decl_list styles, struct slice_option offer,
                                  struct lower_error_list *out);
struct ast_attr_list swipe_rows_placing(struct slice tag, struct ast_attr_list attrs,
                                        struct ast_node_list children, struct style_decl_list styles);
struct ast_attr_list swipe_rows_drawn(struct ast_attr_list attrs, struct style_decl_list styles);
static struct ast_attr_list_option swipe_rows_named_style(void *context, struct slice name);
static bool swipe_rows_class_rows(void *context, struct ast_attr_list attrs,
                                  struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
static struct ast_attr_list_option swipe_rows_no_inherited(void *, struct ast_attr_list);
static struct ast_node swipe_rows_grouped_row(void *context, const struct ast_node *node);
static struct ast_attr_list_option swipe_rows_card_class(void *context, struct ast_attr_list attrs,
                                                         struct generated_style_id_expr_pair_list fixed);

static struct expr swipe_rows_str(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

// The `display` of a shown value: `none` stays `none`, anything else is `flex`, and a value that
// may be `none` at run time becomes a test on it.
static struct expr swipe_rows_shown_one(void *, const struct expr *value) {
    const struct syntax_span span = expr_span(value);
    switch (value->kind) {
    case EXPR_STR:
        return swipe_rows_str(slice_is(value->str.text, "none") ? TEXT("none") : TEXT("flex"), span);
    case EXPR_NONE:
        return swipe_rows_str(TEXT("flex"), span);
    default: {
        struct expr *hidden =
            BOX((struct expr){EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(expr_clone(value)),
                                                      BOX(swipe_rows_str(TEXT("none"), span)), span}});
        return (struct expr){EXPR_TERNARY, .ternary = {hidden, BOX(swipe_rows_str(TEXT("none"), span)),
                                                       BOX(swipe_rows_str(TEXT("flex"), span)), span}};
    }
    }
}

// swipe_rows.rs:764-777
struct expr swipe_rows_shown(const struct expr *value) {
    return swipe_rows_each_value(value, swipe_rows_shown_one, nullptr);
}

// swipe_rows.rs:780-790
struct expr swipe_rows_each_value(const struct expr *value,
                                  struct expr (*f)(void *context, const struct expr *), void *context) {
    if (value->kind != EXPR_TERNARY)
        return f(context, value);
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(value->ternary.condition)),
                                                   BOX(swipe_rows_each_value(value->ternary.yes, f, context)),
                                                   BOX(swipe_rows_each_value(value->ternary.no, f, context)),
                                                   value->ternary.span}};
}

// swipe_rows.rs:793-827
bool swipe_rows_placed(enum generated_style_id style) {
    switch (style) {
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_ALIGN_SELF:
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_ORDER:
    case GENERATED_STYLE_ID_GRID_COLUMN:
    case GENERATED_STYLE_ID_GRID_ROW:
    case GENERATED_STYLE_ID_POSITION_TYPE:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_INSET_BLOCK_START:
    case GENERATED_STYLE_ID_INSET_BLOCK_END:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_Z_INDEX:
        return true;
    default:
        return false;
    }
}

// swipe_rows.rs:829-838
bool swipe_rows_rounds(enum generated_style_id style) {
    switch (style) {
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
        return true;
    default:
        return false;
    }
}

// swipe_rows.rs:852-854
bool swipe_rows_at_row(enum swipe_rows_at self, struct slice tag) {
    return self == SWIPE_ROWS_AT_ROW || (self == SWIPE_ROWS_AT_SECTION && !slice_in(tag, "header", "footer"));
}

// The style named `name` among the file's styles, as its rows.
static struct ast_attr_list_option swipe_rows_named_style(void *context, struct slice name) {
    const struct style_decl_list *styles = context;
    EACH (style, *styles) {
        if (slice_equal(style->name, name))
            return (struct ast_attr_list_option){true, style->attrs};
    }
    return (struct ast_attr_list_option){};
}

static bool swipe_rows_class_rows(void *context, struct ast_attr_list attrs,
                                  struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    return class_rows(attrs, swipe_rows_named_style, context, (struct generated_style_id_expr_pair_list){},
                      out, error);
}

static struct ast_attr_list_option swipe_rows_no_inherited(void *, struct ast_attr_list) {
    return (struct ast_attr_list_option){};
}

static struct ast_node swipe_rows_grouped_row(void *context, const struct ast_node *node) {
    struct grouped_class_rows class = {
        .rows = swipe_rows_class_rows,
        .rows_context = context,
        .inspect = false,
        .without_inherited = swipe_rows_no_inherited,
        .cx = nullptr,
        .follow = TITLE_FOLLOW_NEVER,
    };
    return grouped_row(node, false, class);
}

// The rows of a card's class; none when the class is refused or names no rows.
static struct ast_attr_list_option swipe_rows_card_class(void *context, struct ast_attr_list attrs,
                                                         struct generated_style_id_expr_pair_list fixed) {
    struct slice_ast_attr_list_pair_option rows = {};
    struct lower_error error = {};
    if (!class_rows(attrs, swipe_rows_named_style, context, fixed, &rows, &error) || !rows.some)
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, rows.value.second};
}

// swipe_rows.rs:856-903
struct ast_node swipe_rows_at_expand(enum swipe_rows_at self, const struct ast_node *node,
                                     struct style_decl_list styles) {
    if (node->kind != AST_NODE_ELEMENT)
        return *node;
    const struct slice tag = node->element.tag;
    const struct ast_attr_list attrs = node->element.attrs;
    if (self == SWIPE_ROWS_AT_SECTION && swipe_rows_at_row(self, tag))
        return swipe_rows_grouped(node, swipe_rows_grouped_row, &styles);
    if (self == SWIPE_ROWS_AT_ROW && swipe_rows_row_delete(tag, attrs))
        return swipe_rows_cell(node);
    if (self == SWIPE_ROWS_AT_CARD && swipe_rows_row_delete(tag, attrs))
        return swipe_rows_card(node, swipe_rows_card_class, &styles);
    return *node;
}

// swipe_rows.rs:905-920
enum swipe_rows_at swipe_rows_at_inside(enum swipe_rows_at self, struct slice tag, struct ast_attr_list attrs,
                                        struct ast_node_list children) {
    if (slice_is(tag, "list")) {
        struct slice_option style = {};
        struct lower_error error = {};
        if (!grouped_style(tag, attrs, &style, &error))
            return SWIPE_ROWS_AT_OTHER;
        if (style.some)
            return SWIPE_ROWS_AT_SECTIONS;
        if (cells_rows(tag, attrs, children, false))
            return SWIPE_ROWS_AT_ROW;
        if (cells_cards(tag, attrs))
            return SWIPE_ROWS_AT_CARD;
        return SWIPE_ROWS_AT_OTHER;
    }
    if (slice_is(tag, "section") && self == SWIPE_ROWS_AT_SECTIONS)
        return SWIPE_ROWS_AT_SECTION;
    if (cells_cards(tag, attrs))
        return SWIPE_ROWS_AT_CARD;
    return SWIPE_ROWS_AT_OTHER;
}

// swipe_rows.rs:1025-1033
struct slice_option swipe_rows_swipes(struct slice_option target) {
    if (!target.some)
        return (struct slice_option){true, TEXT("iOS, macOS and Android offer")};
    if (slice_is(target.value, "ios"))
        return (struct slice_option){true, TEXT("iOS offers")};
    if (slice_is(target.value, "macos"))
        return (struct slice_option){true, TEXT("macOS offers")};
    if (slice_is(target.value, "android"))
        return (struct slice_option){true, TEXT("Android offers")};
    return (struct slice_option){};
}

// Whether the last attribute `name` is a literal text equal to `value`.
static bool swipe_rows_literal_is(struct ast_attr_list attrs, struct slice name, struct slice value) {
    const struct ast_attr_option last = swipe_rows_last(attrs, name);
    return last.some && last.value.value.kind == EXPR_STR && slice_equal(last.value.value.str.text, value);
}

// Two errors are the same when their id and span are.
static bool swipe_rows_same_error(struct lower_error a, struct lower_error b) {
    return slice_equal(a.id, b.id) && syntax_span_equal(a.span, b.span);
}

// An attribute that is no row's, card's or list's `delete=`, nor the row look.
static bool swipe_rows_gone(struct slice tag, const struct ast_attr *a) {
    return (slice_is(a->name, "delete") && !slice_is(tag, "list")) || slice_equal(a->name, ROW_LOOK);
}

// swipe_rows.rs:1055-1131 (the element arm of `walk`)
static void swipe_rows_walk_element(const struct ast_node *node, struct swipe_rows_walk w,
                                    struct style_decl_list styles, struct slice_option offer,
                                    struct lower_error_list *out) {
    const struct slice tag = node->element.tag;
    const struct ast_attr_list attrs = node->element.attrs;
    const struct syntax_span span = node->element.span;
    const enum swipe_rows_at at = w.at;
    const bool row = swipe_rows_at_row(at, tag);
    const struct ast_attr *delete = swipe_rows_row_delete(tag, attrs);
    if (delete && !row && at != SWIPE_ROWS_AT_CARD && !slice_is(tag, "list"))
        PUSH(out, ((struct lower_error){TEXT("lower-delete-row"),
                                        TEXT("`delete=` is swipe to delete, for a row of a `list` or a card "
                                             "in a box whose children go down "
                                             "the page, and this element is neither, so it does nothing "
                                             "here: put it on a row of a grouped "
                                             "list's `section` or of a `list`, or on a child of a `column` "
                                             "or `scroll`. The web, Linux and "
                                             "Windows refuse it there (docs/recipes/list-rows.md)"),
                                        delete->span}));
    bool holds_actions = slice_is(tag, "dialog") || swipe_rows_literal_is(attrs, TEXT("role"), TEXT("menu"));
    EACH (a, attrs) {
        if (slice_is(a->name, "popover") || swipe_rows_edge(a))
            holds_actions = true;
    }
    const bool advise = row ? (w.repeated && !delete && !holds_actions) : (w.advise && !holds_actions);
    // Grouped-row layout precedes admission of any lists it contains.
    const struct ast_node expanded = swipe_rows_at_expand(at, node, styles);
    if (expanded.kind != AST_NODE_ELEMENT)
        UNREACHABLE("row expansion keeps an element");
    const struct slice etag = expanded.element.tag;
    const struct ast_attr_list eattrs = expanded.element.attrs;
    const struct ast_node_list echildren = expanded.element.children;
    const struct ast_attr_list all = swipe_rows_placing(etag, eattrs, echildren, styles);
    if (slice_is(etag, "list"))
        swipe_rows_section_list(all, echildren, span, out);
    const struct ast_attr_option destructive_attr = swipe_rows_last(eattrs, TEXT("destructive"));
    const bool destructive = destructive_attr.some && destructive_attr.value.value.kind == EXPR_BOOL
                             && destructive_attr.value.value.bool_.value;
    bool invokes = false;
    EACH (a, eattrs) {
        if (slice_is(a->name, "commandfor") || slice_is(a->name, "popovertarget"))
            invokes = true;
    }
    const bool deletes = w.advise && !row && slice_is(etag, "button") && destructive && !invokes;
    if (offer.some && deletes)
        PUSH(out, ((struct lower_error){
                      TEXT("lower-row-delete-button"),
                      format("if this button deletes the row, write `delete=<its press>` on the row and {} "
                             "it as a swipe; "
                             "the web, Linux and Windows refuse `delete` (docs/recipes/list-rows.md)",
                             offer.value),
                      span}));
    const struct swipe_rows_walk inside = {swipe_rows_at_inside(at, etag, all, echildren), false, advise};
    swipe_rows_walk_nodes(echildren, inside, styles, offer, out);
}

// swipe_rows.rs:1055-1155 (`walk`)
static void swipe_rows_walk_nodes(struct ast_node_list nodes, struct swipe_rows_walk w,
                                  struct style_decl_list styles, struct slice_option offer,
                                  struct lower_error_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            swipe_rows_walk_element(node, w, styles, offer, out);
        } else if (node->kind == AST_NODE_EACH) {
            struct swipe_rows_walk body = w;
            body.repeated = w.repeated || w.at == SWIPE_ROWS_AT_ROW || w.at == SWIPE_ROWS_AT_SECTION;
            swipe_rows_walk_nodes(node->each.body, body, styles, offer, out);
        } else if (node->kind == AST_NODE_USE) {
            const struct swipe_rows_walk inner = {SWIPE_ROWS_AT_OTHER, false, false};
            swipe_rows_walk_nodes(node->use.children, inner, styles, offer, out);
        } else {
            EACH (kids, ast_node_child_lists(node)) {
                swipe_rows_walk_nodes(*kids, w, styles, offer, out);
            }
        }
    }
}

// swipe_rows.rs:1050-1167
struct lower_error_list swipe_rows_unplaced(struct ast_node_list view, struct style_decl_list styles,
                                            struct slice_option target) {
    struct lower_error_list out = {};
    const struct swipe_rows_walk top = {SWIPE_ROWS_AT_OTHER, false, false};
    swipe_rows_walk_nodes(view, top, styles, swipe_rows_swipes(target), &out);
    // A component used twice is inlined twice: one warning for its source.
    uint32_t kept = 0;
    for (uint32_t i = 0; i < out.count; i++) {
        bool seen = false;
        for (uint32_t j = 0; j < kept && !seen; j++)
            seen = swipe_rows_same_error(out.at[j], out.at[i]);
        if (!seen)
            out.at[kept++] = out.at[i];
    }
    out.count = kept;
    return out;
}

// swipe_rows.rs:1171-1185
// `lower-list-section` for a `list` of the attributes `all` (its class's rows first) and
// `children`.
static void swipe_rows_section_list(struct ast_attr_list all, struct ast_node_list children,
                                    struct syntax_span span, struct lower_error_list *out) {
    const struct ast_attr_option virtualized = swipe_rows_last(all, TEXT("virtualized"));
    const bool windowed =
        virtualized.some
        && !(virtualized.value.value.kind == EXPR_BOOL && !virtualized.value.value.bool_.value);
    struct slice_option style = {};
    struct lower_error error = {};
    const bool grouped = grouped_style(TEXT("list"), all, &style, &error) && style.some;
    if (!windowed && cells_sectioned(children)
        && cells_rows(TEXT("list"), all, (struct ast_node_list){}, grouped))
        PUSH(out,
             ((struct lower_error){
                 TEXT("lower-list-section"),
                 TEXT("this `list` holds a `section` but has no `listStyle`, so it is neither a grouped list "
                      "nor a list "
                      "of cells: its rows are drawn as written, with none of the platform's separators or "
                      "pressed-row "
                      "highlight. Sections are a grouped list's: write `listStyle=\"inset-grouped\"` "
                      "(`\"grouped\"`, or "
                      "`\"plain\"` for a plain list's look) on the list and put each of its children in a "
                      "`section`, or "
                      "drop the `section` so each child of the list is a cell; rows of your own drawing say "
                      "`listStyle=\"none\"` (docs/recipes/list-rows.md)"),
                 span}));
}

// swipe_rows.rs:1188-1194
struct ast_attr_list swipe_rows_placing(struct slice tag, struct ast_attr_list attrs,
                                        struct ast_node_list children, struct style_decl_list styles) {
    if (slice_is(tag, "list"))
        return swipe_rows_drawn(attrs, styles);
    EACH (child, children) {
        if (swipe_rows_says(child))
            return swipe_rows_drawn(attrs, styles);
    }
    return (struct ast_attr_list){};
}

// swipe_rows.rs:1198-1223
struct ast_attr_list swipe_rows_drawn(struct ast_attr_list attrs, struct style_decl_list styles) {
    // Only the semantics adds non-enum prop ascriptions; enum ascriptions
    // also survive the plan's expansion and must keep its admission decision.
    struct ast_attr_list untyped_attrs = {};
    EACH (a, attrs) {
        struct ast_attr b = *a;
        b.value = swipe_rows_untyped(&a->value, true);
        PUSH(&untyped_attrs, b);
    }
    const struct ast_attr_list_ast_attr_list_option_pair parts = grouped_split(untyped_attrs);
    const struct ast_attr_list rest = parts.second.some ? parts.second.value : untyped_attrs;
    struct slice_ast_attr_list_pair_option class = {};
    struct lower_error error = {};
    const bool class_ok = class_rows(rest, swipe_rows_named_style, &styles,
                                     (struct generated_style_id_expr_pair_list){}, &class, &error);
    struct ast_attr_list out = {};
    EXTEND(&out, parts.first);
    if (class_ok && class.some)
        EXTEND(&out, class.value.second);
    EACH (a, rest) {
        if (!slice_is(a->name, "class"))
            PUSH(&out, ast_attr_clone(a));
    }
    return out;
}

// swipe_rows.rs:1227-1235
struct ast_attr_list_option swipe_rows_stray(struct slice tag, struct ast_attr_list attrs) {
    // `-exact-row-look` speaks only to a grouped list's row (`grouped::row`), which took it out.
    bool any = false;
    EACH (a, attrs) {
        if (swipe_rows_gone(tag, a))
            any = true;
    }
    if (!any)
        return (struct ast_attr_list_option){};
    struct ast_attr_list kept = {};
    EACH (a, attrs) {
        if (!swipe_rows_gone(tag, a))
            PUSH(&kept, ast_attr_clone(a));
    }
    return (struct ast_attr_list_option){true, kept};
}

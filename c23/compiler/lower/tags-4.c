// contract/lower/src/tags.rs
#include "lower.h"

static bool tags_validate_scroll_start(struct ast_attr_list expanded, const struct ast_attr *start,
                                       struct lower_error *error);

// The attributes as the overflow rules read them.
static struct ast_attr_ref_list tags_attr_refs(struct ast_attr_list attrs) {
    struct ast_attr_ref_list refs = {};
    EACH (a, attrs)
        PUSH(&refs, a);
    return refs;
}

// The first attribute with this name, or null.
static const struct ast_attr *tags_first_named(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// The last attribute with this name, or null.
static const struct ast_attr *tags_last_named(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// Whether some attribute with this name is `true`.
static bool tags_true_named(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name) && a->value.kind == EXPR_BOOL && a->value.bool_.value)
            return true;
    return false;
}

// A text expression at `span`: `Expr::Str`.
static struct expr tags_text_expr(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

// Whether a template has text of its own.
static bool tags_has_text_part(struct template_part_list parts) {
    EACH (part, parts)
        if (part->kind == TEMPLATE_PART_TEXT && part->text.length > 0)
            return true;
    return false;
}

// tags.rs:1109-1142
// Where a `scroll` opens: at the end of the one axis it scrolls along, `x`.
static bool tags_validate_scroll_start(struct ast_attr_list expanded, const struct ast_attr *start,
                                       struct lower_error *error) {
    if (!(start->value.kind == EXPR_STR && slice_in(start->value.str.text, "start", "end")))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("`scroll-start` is `start` (the default) or `end` (the scroll opens at its trailing edge)"),
            start->span, error);
    struct overflow_overflow overflow = overflow_overflow_of(tags_attr_refs(expanded), TEXT("scroll"));
    if (!overflow_overflow_clipped_horizontal(&overflow))
        return error_err(TEXT("lower-scroll-start"),
                         TEXT("`scroll-start` on a `scroll` needs one that scrolls sideways only: write "
                              "`overflow-x=\"scroll\" overflow-y=\"hidden\"`. A vertical transcript is a "
                              "`list virtualized=true` (`contract vocab chat-thread`)"),
                         start->span, error);
    EACH (a, expanded) {
        if (slice_is(a->name, "scrollLeft") || slice_is(a->name, "scrollTop"))
            return error_err(
                TEXT("lower-scroll-start"),
                format("`{}` and `scroll-start` both say where this scroll opens; keep one", a->name),
                a->span, error);
    }
    return true;
}

// tags.rs:1147-1232
// A list's row-size estimate is the virtualized list's host policy (LLP 1010
// §6.5); the fixed-height windowed list it once also named is deleted (LLP
// 1070 stage 1), so a hint without `virtualized=true` says how to migrate.
bool tags_validate_list(struct slice tag, struct ast_attr_list expanded, struct syntax_span span,
                        struct lower_error *error) {
    bool virtualized = slice_is(tag, "list") && tags_true_named(expanded, TEXT("virtualized"));
    // A virtualized list's first window, and where it opens (its value is
    // checked with the list's, `collection.rs`).
    static const struct slice WINDOW_NAMES[] = {TEXT("initial-item-count"), TEXT("scroll-start")};
    for (size_t k = 0; k < sizeof WINDOW_NAMES / sizeof WINDOW_NAMES[0]; k++) {
        struct slice name = WINDOW_NAMES[k];
        const struct ast_attr *a = virtualized ? nullptr : tags_first_named(expanded, name);
        if (!a)
            continue;
        if (slice_is(name, "scroll-start") && slice_is(tag, "scroll")) {
            if (!tags_validate_scroll_start(expanded, a, error))
                return false;
            continue;
        }
        return error_err(TEXT("lower-list-virtualized"),
                         format("`{}` is a virtualized list's; it goes on `list virtualized=true` (a chat's "
                                "transcript: `contract vocab chat-thread`)",
                                name),
                         a->span, error);
    }
    const struct ast_attr *count = tags_first_named(expanded, TEXT("initial-item-count"));
    if (count) {
        const struct expr *value = &count->value;
        bool whole = value->kind == EXPR_NUMBER && value->number.value == trunc(value->number.value)
                     && value->number.value >= 1.0 && value->number.value <= 64.0;
        if (!whole)
            return error_err(TEXT("lower-list-height"),
                             TEXT("`initial-item-count` is one literal whole number of rows, 1 to 64"),
                             count->span, error);
    }
    const struct ast_attr *fixed = tags_first_named(expanded, TEXT("item-height"));
    if (fixed)
        return error_err(TEXT("lower-list-height"),
                         TEXT("`item-height` was the deleted windowed list's; write `virtualized=true "
                              "estimated-item-height=N`, which measures every row"),
                         fixed->span, error);
    const struct ast_attr *estimate = nullptr;
    EACH (a, expanded) {
        if (slice_in(a->name, "estimated-item-height", "estimated-item-width")) {
            estimate = a;
            break;
        }
    }
    if (!estimate)
        return true;
    if (!slice_is(tag, "list"))
        return error_err(TEXT("lower-list-height"), TEXT("row height hints belong on `list`"), span, error);
    if (!tags_true_named(expanded, TEXT("virtualized")))
        return error_err(
            TEXT("lower-list-virtualized"),
            format("`{}` is a virtualized list's estimate; add `virtualized=true` (the windowed list "
                   "without it is deleted)",
                   estimate->name),
            estimate->span, error);
    // A computed estimate is read again as it changes (LLP 1070); a literal one is positive.
    struct f64_option literal = values_numeric_literal(&estimate->value);
    bool positive;
    if (literal.some)
        positive = isfinite(literal.value) && literal.value > 0.0;
    else
        positive = !(estimate->value.kind == EXPR_STR || estimate->value.kind == EXPR_BOOL);
    if (!positive)
        return error_err(TEXT("lower-list-height"),
                         format("virtualized lists accept one positive `{}`, a literal or a computed number",
                                estimate->name),
                         estimate->span, error);
    return true;
}

// tags.rs:1247-1270
// What Contract calls an HTML element it spells differently.
struct slice_option tags_html_tag(struct slice name) {
    if (slice_is(name, "div"))
        return (struct slice_option){true,
                                     TEXT("a flex container is `column` or `row`, and a plain box `view`")};
    if (slice_in(name, "span", "b", "i"))
        return (struct slice_option){true, TEXT("text is `text`")};
    if (slice_is(name, "heading"))
        return (struct slice_option){true, TEXT("a heading is `h1` (to `h6` for the level)")};
    if (slice_in(name, "small", "code", "pre", "paragraph", "subtitle"))
        return (struct slice_option){true, TEXT("text is `text`, styled by its attributes (`font-size`, "
                                                "`font-family`, `white-space`)")};
    if (slice_is(name, "form"))
        return (struct slice_option){true,
                                     TEXT("there is no `form`: a field's Enter is its `submit` (`input … "
                                          "submit=save`), and a `button`'s `press` acts")};
    if (slice_is(name, "grid"))
        return (struct slice_option){true, TEXT("a grid is `view display=\"grid\"` with "
                                                "`grid-template-columns`, or a `column` of `row`s")};
    if (slice_in(name, "hstack", "vstack", "stack", "flex"))
        return (struct slice_option){true, TEXT("a horizontal stack is `row`, a vertical one `column`")};
    if (slice_in(name, "container", "card"))
        return (struct slice_option){true, TEXT("a box is `view` (or `column`, `row`), styled by a `style` "
                                                "declared in this file")};
    if (slice_is(name, "spacer"))
        return (struct slice_option){true, TEXT("a spacer is `view flex=1` in a `row` or `column`")};
    if (slice_is(name, "divider"))
        return (struct slice_option){true, TEXT("a divider is `hr`")};
    if (slice_is(name, "br"))
        return (struct slice_option){true, TEXT("a line break is a new `text`, or `\\n` in a string with "
                                                "`white-space=\"pre-line\"`")};
    if (slice_is(name, "icon"))
        return (struct slice_option){true, TEXT("an icon is `image \"symbol:<role>\"`, or an `svg`")};
    if (slice_in(name, "img", "picture"))
        return (struct slice_option){true, TEXT("an image is `image`")};
    if (slice_is(name, "a"))
        return (struct slice_option){true, TEXT("a link is `link`")};
    if (slice_in(name, "title", "meta"))
        return (struct slice_option){true,
                                     TEXT("a page's title and description are `head title=… description=…`")};
    return (struct slice_option){};
}

// tags.rs:1273-1307
// Exclusions wrap their parent's text and must be positioned by that parent.
bool tags_check_exclusion(const struct tag *tag, struct ast_attr_list attrs, bool parent_positioned,
                          struct lower_error *error) {
    // @ref LLP 1043.000 §3 D1 — dynamic positioning is checked by layout.
    const struct ast_attr *wrap = tags_first_named(attrs, TEXT("wrap-flow"));
    if (wrap && wrap->value.kind == EXPR_STR && slice_is(wrap->value.str.text, "both")) {
        const struct ast_attr *position = tags_first_named(attrs, TEXT("position"));
        bool absolute = false;
        EACH (style, tag->fixed_styles)
            if (style->first == GENERATED_STYLE_ID_POSITION_TYPE && slice_is(style->second, "absolute"))
                absolute = true;
        bool wrong_position =
            position ? position->value.kind == EXPR_STR && !slice_is(position->value.str.text, "absolute")
                     : !absolute;
        if (wrong_position)
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`wrap-flow: both` requires `position: absolute` in exact3 v1"), wrap->span,
                             error);
        if (!parent_positioned)
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("`wrap-flow: both` wraps its parent's text; give the parent `position: relative`"),
                wrap->span, error);
    }
    return true;
}

// tags.rs:1311-1327
// How an element is a flex or grid container, if it is: its tag, or a
// literal `display` (LLP 1093 §1).
struct slice_option tags_flex_container(struct slice tag, struct ast_attr_list attrs) {
    const struct ast_attr *last = tags_last_named(attrs, TEXT("display"));
    struct slice_option display = {};
    if (last && last->value.kind == EXPR_STR)
        display = (struct slice_option){true, last->value.str.text};
    if (display.some) {
        if (slice_in(display.value, "flex", "grid", "inline-flex", "inline-grid"))
            return (struct slice_option){true, TEXT("a `display` of flex or grid")};
        return (struct slice_option){};
    }
    if (slice_in(tag, "column", "row"))
        return (struct slice_option){true, tag};
    return (struct slice_option){};
}

// tags.rs:1331-1339
// @ref LLP 1093 §1 — a flex or grid container is never a multi-column one:
// CSS ignores the rows there, so they are refused rather than dropped.
bool tags_multicol_on_flex(struct slice tag, const struct ast_attr *a, struct lower_error *error) {
    if (tags_multicol(a->name))
        return error_err(
            TEXT("lower-attr-tag"),
            format("`{}` makes a block a multi-column container, and `{}` makes a flex or grid container, "
                   "where CSS ignores it; write `view` (a block) for columns",
                   a->name, tag),
            a->span, error);
    return true;
}

// tags.rs:1341-1353
bool tags_multicol(struct slice name) {
    return slice_in(name, "columns", "column-count", "column-width", "column-fill", "column-rule",
                    "column-rule-width", "column-rule-style", "column-rule-color");
}

// Texts, their emphasis and images alone, an `if` or a `for` of them included.
static bool tags_words(const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return tags_paragraph(node->element.tag) || slice_in(node->element.tag, "strong", "em", "image");
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return false;
    default:
        EACH (kid, ast_node_children(node))
            if (!tags_words(*kid))
                return false;
        return true;
    }
}

static bool tags_all_words(struct ast_node_list nodes) {
    EACH (node, nodes)
        if (!tags_words(node))
            return false;
    return true;
}

// tags.rs:1374-1404
// @ref LLP 1115 §3, LLP 1115.000 D3.5 — a link's unsaid colour is the
// platform's link role (the tint on iOS, `linkColor` on macOS, the
// accent on the web), as the UA's `a:link` is: a run with an `href` in
// its paragraph, and a block `link` of text (a `tel:` or `mailto:`
// value, a "Learn more"), which a hand-built screen draws in the tint.
// A `link` holding a row or a column, or given a `role`, is its
// author's row or button and keeps inheriting. Pushed before the
// author's rows, so a `color` on the link, the run or a class wins. A
// terminal entry's block link is left as it is: what a terminal shows
// for a link is the terminal's to decide.
void lower_lowerer_link_color(struct lower_lowerer *self, struct slice tag, struct slice_option parent_tag,
                              struct ast_attr_list attrs, struct ast_node_list children,
                              struct syntax_span at, const struct types_scope *scope, uint16_t locals,
                              struct bindings_row_list *bindings) {
    struct expr_option chosen_option = lower_lowerer_link_colour(self, tag, parent_tag, attrs, children);
    if (!chosen_option.some)
        return;
    struct expr chosen = chosen_option.value;
    // An author's colour wins over this one. A class that is only sometimes on, and sets one,
    // is a choice between the two.
    const struct ast_attr *ink = tags_last_named(attrs, TEXT("color"));
    if (!ink || control_roles_may_be(&ink->value, TEXT("LinkText"))) {
        if (!self->cx.accent_link.some)
            self->cx.accent_link = (struct syntax_span_option){true, at};
    }
    struct plan_code link = {};
    if (chosen.kind == EXPR_STR && slice_is(chosen.str.text, "LinkText")) {
        link = lower_lowerer_fixed(self, true, TEXT("LinkText"));
    } else {
        // A value the attribute's own lowering refuses is said there.
        struct lower_error refusal = {};
        if (!lower_lowerer_expr_code(self, &chosen, scope, locals, &link, &refusal))
            return;
    }
    PUSH(bindings, lower_style_row(GENERATED_STYLE_ID_TEXT_COLOR, link, IMPLIED));
}

// tags.rs:1409-1464
// The colour a link's text takes when its author writes none: `LinkText`,
// or `inherit` where its computed target is empty; `None` for a node that
// is no link's text (a state part's base, LLP 1121 D8, reads it too).
struct expr_option lower_lowerer_link_colour(struct lower_lowerer *self, struct slice tag,
                                             struct slice_option parent_tag, struct ast_attr_list attrs,
                                             struct ast_node_list children) {
    const struct ast_attr *href = tags_last_named(attrs, TEXT("href"));
    bool has_role = tags_first_named(attrs, TEXT("role")) != nullptr;
    bool run = slice_is(tag, "text") && parent_tag.some && tags_paragraph(parent_tag.value) && href;
    bool block = slice_is(tag, "link") && self->profile != PROFILE_TERMINAL && !has_role && children.count > 0
                 && tags_all_words(children);
    if (!(run || block))
        return (struct expr_option){};
    struct syntax_span span = href ? expr_span(&href->value) : (struct syntax_span){};
    if (href && href->value.kind == EXPR_STR && href->value.str.text.length == 0)
        return (struct expr_option){};
    if (!href || href->value.kind == EXPR_STR)
        return (struct expr_option){true, tags_text_expr(TEXT("LinkText"), span)};
    const struct expr *to = &href->value;
    // A written target, a `path(...)` route URL, a template with words of its own,
    // or a block `link` that is its `press`: a link whatever happens.
    if (to->kind == EXPR_CALL && slice_is(to->call.name, "path"))
        return (struct expr_option){true, tags_text_expr(TEXT("LinkText"), span)};
    if (to->kind == EXPR_TEMPLATE && tags_has_text_part(to->template.parts))
        return (struct expr_option){true, tags_text_expr(TEXT("LinkText"), span)};
    struct expr empty = {
        EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(expr_clone(to)), BOX(tags_text_expr(TEXT(""), span)), span}};
    struct expr result = {EXPR_TERNARY, .ternary = {BOX(empty), BOX(tags_text_expr(TEXT("inherit"), span)),
                                                    BOX(tags_text_expr(TEXT("LinkText"), span)), span}};
    return (struct expr_option){true, result};
}

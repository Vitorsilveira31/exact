// contract/lower/src/grouped/inset.rs
#include "../lower.h"

static const struct slice STYLES_1[] = {TEXT("inset-grouped"), TEXT("grouped"), TEXT("plain")};
const struct slice_list STYLES = {(void *)STYLES_1, 3, 0};

// The last attribute with this name, as `iter().rev().find` gives it.
static const struct ast_attr *last_attr_named(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

// Whether an attribute is a text row with this value.
static bool has_text_row(struct ast_attr_list attrs, struct slice text) {
    EACH (a, attrs)
        if (a->value.kind == EXPR_STR && slice_equal(a->value.str.text, text))
            return true;
    return false;
}

// Whether `e` is a text that names the grouped metric `name`.
static bool is_metric_text(const struct expr *e, struct slice name) {
    return e->kind == EXPR_STR && slice_equal(e->str.text, metrics_grouped(name));
}

// Whether a value is one of the row insets that widen to the readable width.
static bool is_row_inset(struct slice value) {
    static const struct slice NAMES[] = {
        TEXT("row-inset"),     TEXT("row-padding-end"),      TEXT("label-inset-plain"),
        TEXT("swipe-padding"), TEXT("button-padding-start"), TEXT("button-padding-end")};
    for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++)
        if (slice_equal(value, metrics_grouped(NAMES[i])))
            return true;
    return false;
}

// Whether a list's nodes contain a `header`.
static bool has_header(struct ast_node_list nodes) {
    EACH (n, ast_node_walk(nodes))
        if (grouped_is(*n, TEXT("header")))
            return true;
    return false;
}

// The sheet with its look. Its inset is kept only for an `inset-grouped` list.
static struct inset_sheet_option sheet_of(struct look_option look, struct f64_syntax_span_pair_option inset,
                                          bool windowed) {
    if (!look.some)
        return (struct inset_sheet_option){};
    if (!slice_is(look.value.style, "inset-grouped"))
        inset = (struct f64_syntax_span_pair_option){};
    return (struct inset_sheet_option){true, {look.value, inset, windowed}};
}

// inset.rs:18-59
bool inset_look(struct slice written, struct syntax_span span, struct look *out, struct lower_error *error) {
    struct slice_list words = slice_split_ascii_whitespace(written);
    struct slice first = words.count ? words.at[0] : (struct slice){};
    bool known = false;
    struct slice style = {};
    EACH (s, STYLES)
        if (slice_equal(*s, first)) {
            style = *s;
            known = true;
            break;
        }
    if (!known)
        return error_err(
            TEXT("lower-grouped-list"),
            format(
                "`listStyle=\"{}\"` is not a list style; styles: {}, or `none` for rows of your own drawing",
                written, slice_join(STYLES, TEXT(", "))),
            span, error);
    struct look look = {style, false, false};
    for (uint32_t i = 1; i < words.count; i++) {
        struct slice word = words.at[i];
        bool *asked;
        bool fits;
        const char *remedy;
        if (slice_is(word, "compact")) {
            asked = &look.compact;
            fits = !slice_is(style, "plain");
            remedy = "`compact` brings the sections of an `inset-grouped` or `grouped` list closer together, "
                     "and a "
                     "`plain` list has no space between them";
        } else if (slice_is(word, "readable")) {
            asked = &look.readable;
            fits = slice_is(style, "plain");
            remedy = "`readable` keeps the rows of a `plain` list to the readable width, and a card has "
                     "margins of "
                     "its own";
        } else {
            return error_err(
                TEXT("lower-grouped-list"),
                format("`{}` in `listStyle=\"{}\"` is not a list style's word: write `compact` after "
                       "`inset-grouped` or `grouped`, or `readable` after `plain`",
                       word, written),
                span, error);
        }
        if (!fits)
            return error_err(TEXT("lower-grouped-list"),
                             format("{}: write `listStyle=\"{}\"`", remedy, style), span, error);
        if (*asked)
            return error_err(TEXT("lower-grouped-list"),
                             format("write `{}` once in `listStyle=\"{}\"`", word, written), span, error);
        *asked = true;
    }
    *out = look;
    return true;
}

// inset.rs:63-71
struct expr_ref_x2_option inset_section_bottoms(const struct expr *value) {
    if (value->kind != EXPR_TERNARY)
        return (struct expr_ref_x2_option){};
    const struct expr *footer = value->ternary.yes;
    const struct expr *bare = value->ternary.no;
    if (!is_metric_text(footer, TEXT("section-bottom-footer")))
        return (struct expr_ref_x2_option){};
    if (!is_metric_text(bare, TEXT("section-bottom"))
        && !is_metric_text(bare, TEXT("compact-section-bottom")))
        return (struct expr_ref_x2_option){};
    return (struct expr_ref_x2_option){true, {.at = {footer, bare}}};
}

// inset.rs:75-89
struct generated_style_id_expr_pair_list inset_list_space(struct look look, struct ast_node_list children,
                                                          struct syntax_span span) {
    struct generated_style_id_expr_pair_list space = {};
    if (slice_is(look.style, "plain"))
        return space;
    // UIKit leaves space after the final footer, outside the section margins.
    PUSH(&space, {GENERATED_STYLE_ID_PADDING_BOTTOM, grouped_mv(TEXT("list-bottom"), span)});
    // No section made by a loop or a condition is known to be the first, so each has the compact
    // margin. The list then holds the rest of the space above the first card.
    bool made = children.count && children.at[0].kind != AST_NODE_ELEMENT;
    if (look.compact && made && !has_header(children))
        PUSH(&space, {GENERATED_STYLE_ID_PADDING_TOP, grouped_mv(TEXT("compact-list-top"), span)});
    return space;
}

// inset.rs:101-137
bool inset_sheet(struct slice tag, struct ast_attr_list attrs, struct inset_sheet_option *out,
                 struct lower_error *error) {
    struct look_option look = {};
    if (!grouped_looks(tag, attrs, &look, error))
        return false;
    bool windowed = collection_is_virtual_list(tag, attrs);
    struct f64_syntax_span_pair_option inset = {};
    const struct ast_attr *a = last_attr_named(attrs, CARD_INSET);
    if (a) {
        bool sided =
            look.some
            && (slice_is(look.value.style, "inset-grouped") || slice_is(look.value.style, "grouped"));
        if (!sided)
            return error_err(TEXT("lower-grouped-list"),
                             TEXT("`cardInset` sets the side margins of section cards. Use `list "
                                  "listStyle=\"inset-grouped\"` or remove `cardInset`."),
                             a->span, error);
        if (a->value.kind == EXPR_STR && slice_is(a->value.str.text, "automatic")) {
            *out = sheet_of(look, (struct f64_syntax_span_pair_option){}, windowed);
            return true;
        }
        struct f64_option value = values_numeric_literal(&a->value);
        if (!value.some || !(value.value >= 0. && isfinite(value.value)))
            return error_err(TEXT("lower-grouped-list"),
                             TEXT("Write a nonnegative number literal such as `cardInset=8`, or use "
                                  "`cardInset=\"automatic\"` for platform margins."),
                             a->span, error);
        inset = (struct f64_syntax_span_pair_option){true, {value.value, a->span}};
    }
    *out = sheet_of(look, inset, windowed);
    return true;
}

// inset.rs:141-147
struct slice_option look_variant(struct look self) {
    if (slice_is(self.style, "inset-grouped") && self.compact)
        return (struct slice_option){true, TEXT("inset-grouped compact")};
    if (slice_is(self.style, "grouped") && self.compact)
        return (struct slice_option){true, TEXT("grouped compact")};
    if (self.readable)
        return (struct slice_option){true, TEXT("plain readable")};
    return (struct slice_option){};
}

// inset.rs:151-173
struct slice_syntax_span_option_pair_x2 look_uses(struct look self, struct ast_attr_list attrs,
                                                  struct ast_node_list sections) {
    struct syntax_span_option listed = {};
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_is(attrs.at[i].name, "listStyle")) {
            listed = (struct syntax_span_option){true, attrs.at[i].span};
            break;
        }
    struct slice font = metrics_grouped(TEXT("heading-font"));
    struct syntax_span_option strong = {};
    EACH (node, ast_node_walk(sections)) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT && grouped_is(n, TEXT("header"))
            && has_text_row(n->element.attrs, font) && n->element.children.count) {
            strong = (struct syntax_span_option){true, ast_node_span(&n->element.children.at[0])};
            break;
        }
    }
    return (struct slice_syntax_span_option_pair_x2){
        .at = {{TEXT("compact"), self.compact ? listed : (struct syntax_span_option){}},
               {TEXT("strong"), strong}}};
}

// inset.rs:179-207
void inset_widen(struct ast_node_list *nodes) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            // A swiped disclosure already pads its summary and indents its body.
            if (slice_is(node->element.tag, "details"))
                RETAIN(a, &node->element.attrs, !slice_is(a->name, "ua:padding-left"));
            EACH (a, node->element.attrs)
                if (slice_starts(a->name, GROUPED_MARK) && a->value.kind == EXPR_STR
                    && is_row_inset(a->value.str.text))
                    a->value.str.text = READABLE_ROW_INSET;
        }
        EACH (kids, ast_node_child_lists_mut(node))
            inset_widen(*kids);
    }
}

// inset.rs:211-217
struct slice inset_sheet_gap(struct inset_sheet self, struct slice side) {
    if (slice_is(side, "section-top") && self.look.compact)
        return TEXT("compact-section-top");
    if (slice_is(side, "section-bottom") && self.look.compact)
        return TEXT("compact-section-bottom");
    return side;
}

// inset.rs:220-222
bool inset_sheet_heads(struct inset_sheet self, struct ast_node_list label) {
    return !slice_is(self.look.style, "plain") && messages_prominent(label);
}

// inset.rs:224-229
struct ast_attr inset_sheet_margin(struct inset_sheet self, struct slice side, struct slice edge,
                                   struct syntax_span span) {
    if (self.inset.some)
        return grouped_n(side, self.inset.value.first, self.inset.value.second);
    return grouped_m(side, edge, span);
}

// inset.rs:231-242
struct ast_attr inset_sheet_padding(struct inset_sheet self, struct slice side, struct syntax_span span) {
    if (self.inset.some) {
        struct slice value = metrics_grouped_label(self.inset.value.first);
        return grouped_s(side, value, self.inset.value.second);
    }
    struct slice edge;
    if (slice_is(self.look.style, "inset-grouped"))
        edge = TEXT("label-inset");
    else if (slice_is(self.look.style, "grouped"))
        edge = TEXT("label-inset-edge");
    else
        edge = TEXT("label-inset-plain");
    return grouped_m(side, edge, span);
}

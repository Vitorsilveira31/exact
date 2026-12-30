// contract/lower/src/grouped.rs
#include "lower.h"

static bool grouped_shown_or_hidden(const struct expr *value);

static bool grouped_section_has_row(struct generated_style_id_list rows, enum generated_style_id id) {
    EACH (row, rows) {
        if (*row == id)
            return true;
    }
    return false;
}

static struct ast_node_option grouped_section_fold(const struct ast_node *node,
                                                   struct u32_u8_pair_set declaration_arms) {
    if (!grouped_is(node, TEXT("header")) && !grouped_is(node, TEXT("footer")))
        return (struct ast_node_option){};
    return messages_fold_label(node, declaration_arms);
}

static bool grouped_section_authors_bottom(const struct grouped_class_rows *class,
                                           struct ast_attr_list attrs) {
    EACH (a, grouped_class_rows_written(class, attrs)) {
        if (grouped_section_has_row(valued_rows(a), GENERATED_STYLE_ID_MARGIN_BOTTOM))
            return true;
    }
    return false;
}

// The span of the first margin-bottom that a node of `last` writes, in source order.
static bool grouped_section_spaced(const struct grouped_class_rows *class, struct ast_node_list last,
                                   struct syntax_span *at) {
    EACH (node, ast_node_walk(last)) {
        if ((*node)->kind != AST_NODE_ELEMENT)
            continue;
        EACH (a, grouped_class_rows_written(class, (*node)->element.attrs)) {
            if (grouped_section_has_row(valued_rows(a), GENERATED_STYLE_ID_MARGIN_BOTTOM)) {
                *at = a->span;
                return true;
            }
        }
    }
    return false;
}

static bool grouped_section_check_label(const struct ast_node *label, struct lower_error *error) {
    if (label->kind != AST_NODE_ELEMENT || messages_text_label(label->element.tag, label->element.children))
        return true;
    struct slice_syntax_span_pair at =
        messages_label(label->element.tag, label->element.children, label->element.span);
    return error_err(TEXT("lower-grouped-list"), at.first, at.second, error);
}

// Whether a section draws the row `row` of its attribute `a`.
static bool grouped_section_drawn(const struct ast_attr *a, enum generated_style_id row) {
    switch (row) {
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
        return true;
    case GENERATED_STYLE_ID_DISPLAY:
        return grouped_shown_or_hidden(&a->value);
    default:
        return !generated_style_id_affects_layout(row) || generated_style_id_affects_text(row)
               || generated_style_id_inherited(row);
    }
}

static bool grouped_section_all_drawn(const struct ast_attr *a) {
    EACH (row, valued_rows(a)) {
        if (!grouped_section_drawn(a, *row))
            return false;
    }
    return true;
}

// The header or footer of a section, styled as the list's labels.
static struct ast_node grouped_section_label(struct inset_sheet list, const struct ast_node *node,
                                             bool footer) {
    if (node->kind != AST_NODE_ELEMENT)
        UNREACHABLE("a header or footer is an element");
    struct slice tag = node->element.tag;
    struct syntax_span span = node->element.span;
    struct ast_node_list children = node->element.children;
    struct slice font = TEXT("header-font");
    struct slice ink = TEXT("header-color");
    if (inset_sheet_heads(list, children)) {
        font = TEXT("heading-font");
        ink = TEXT("heading-color");
    }
    struct ast_attr_list rows = {};
    PUSH(&rows, grouped_s(TEXT("box-sizing"), TEXT("border-box"), span));
    PUSH(&rows, inset_sheet_padding(list, TEXT("padding-left"), span));
    PUSH(&rows, inset_sheet_padding(list, TEXT("padding-right"), span));
    if (footer) {
        PUSH(&rows, grouped_m(TEXT("padding-top"), TEXT("footer-padding-top"), span));
        PUSH(&rows, grouped_m(TEXT("padding-bottom"), TEXT("footer-padding-bottom"), span));
        PUSH(&rows, grouped_m(TEXT("font-size"), TEXT("footer-font"), span));
        PUSH(&rows, grouped_s(TEXT("color"), SECONDARY, span));
    } else {
        PUSH(&rows, grouped_m(TEXT("padding-top"), TEXT("header-padding-top"), span));
        PUSH(&rows, grouped_m(TEXT("padding-bottom"), TEXT("header-padding-bottom"), span));
        PUSH(&rows, grouped_m(TEXT("font-size"), font, span));
        PUSH(&rows, grouped_m(TEXT("color"), ink, span));
        PUSH(&rows, grouped_m(TEXT("font-weight"), TEXT("header-weight"), span));
    }
    EXTEND(&rows, ast_attr_list_clone(node->element.attrs));
    return (struct ast_node){.kind = AST_NODE_ELEMENT,
                             .element = {.tag = tag,
                                         .positional = expr_list_clone(node->element.positional),
                                         .attrs = rows,
                                         .children = ast_node_list_clone(children),
                                         .span = span,
                                         .instance = node->element.instance}};
}

static bool grouped_section_footer(void *context, const struct ast_node *node, struct ast_node *out,
                                   struct lower_error *error) {
    const struct inset_sheet *list = context;
    (void)error;
    *out = grouped_is(node, TEXT("footer")) ? grouped_section_label(*list, node, true) : ast_node_clone(node);
    return true;
}

// The rows of a section, each styled by the row function of its context.
struct grouped_section_row {
    bool separated;
    struct grouped_class_rows class;
};

static struct ast_node grouped_section_row_node(void *context, const struct ast_node *node) {
    const struct grouped_section_row *row = context;
    return grouped_row(node, row->separated, row->class);
}

static bool grouped_section_styled(void *context, const struct ast_node *node, struct ast_node *out,
                                   struct lower_error *error) {
    (void)error;
    *out = swipe_rows_grouped(node, grouped_section_row_node, context);
    return true;
}

struct grouped_section_call {
    struct inset_sheet list;
    bool first;
    struct grouped_class_rows class;
    struct u32_u8_pair_set declaration_arms;
};

static bool grouped_section_over(void *context, const struct ast_node *node, struct ast_node *out,
                                 struct lower_error *error) {
    const struct grouped_section_call *call = context;
    return grouped_section(call->list, node, call->first, call->class, call->declaration_arms, out, error);
}

// grouped.rs:422-445
bool grouped_sections(struct inset_sheet list, struct ast_node_list children, struct grouped_class_rows class,
                      struct u32_u8_pair_set declaration_arms, struct ast_node_list *out,
                      struct lower_error *error) {
    struct ast_node_list sections = {};
    for (uint32_t i = 0; i < children.count; i++) {
        struct grouped_section_call call = {list, i == 0 && children.at[i].kind == AST_NODE_ELEMENT, class,
                                            declaration_arms};
        struct ast_node section;
        if (!cell_over(&children.at[i], grouped_section_over, &call, &section, error))
            return false;
        PUSH(&sections, section);
    }
    // The other hosts have no readable width.
    if (list.look.readable && class.cx && class.cx->shortcut_platform.some
        && slice_is(class.cx->shortcut_platform.value, "ios"))
        inset_widen(&sections);
    *out = sections;
    return true;
}

// grouped.rs:451-453
bool grouped_is(const struct ast_node *node, struct slice name) {
    return node->kind == AST_NODE_ELEMENT && slice_equal(node->element.tag, name);
}

// grouped.rs:458-466
// Whether a section's `display` only shows or hides it: `"block"` or `"none"`, written or chosen
// between, or unset (the side of a class choice that sets none).
static bool grouped_shown_or_hidden(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        return slice_is(value->str.text, "block") || slice_is(value->str.text, "none");
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return grouped_shown_or_hidden(value->ternary.yes) && grouped_shown_or_hidden(value->ternary.no);
    case EXPR_LET:
        return grouped_shown_or_hidden(value->let.body);
    default:
        return false;
    }
}

// grouped.rs:468-876
bool grouped_section(struct inset_sheet list, const struct ast_node *node, bool first,
                     struct grouped_class_rows class, struct u32_u8_pair_set declaration_arms,
                     struct ast_node *out, struct lower_error *error) {
    if (node->kind != AST_NODE_ELEMENT)
        UNREACHABLE("`over` passes elements");
    struct slice tag = node->element.tag;
    struct ast_attr_list attrs = node->element.attrs;
    struct syntax_span span = node->element.span;
    struct ast_node_list children = node->element.children;
    struct slice style = list.look.style;
    if (!slice_is(tag, "section"))
        return error_err(TEXT("lower-grouped-list"),
                         format("a grouped list holds `section`s, not `{}`: put rows in a `section`", tag),
                         span, error);
    // LLP 1116.017 D3, before the label's check: copied only when one folds.
    struct ast_node_list folded = {};
    bool any_fold = false;
    for (uint32_t i = 0; i < children.count; i++) {
        struct ast_node_option fold = grouped_section_fold(&children.at[i], declaration_arms);
        any_fold |= fold.some;
        PUSH(&folded, fold.some ? fold.value : children.at[i]);
    }
    if (any_fold)
        children = folded;
    uint32_t head = 0;
    while (head < children.count && grouped_is(&children.at[head], TEXT("header")))
        head++;
    uint32_t tail = 0;
    while (tail < children.count - head
           && grouped_is(&children.at[children.count - 1 - tail], TEXT("footer")))
        tail++;
    if (head > 1 || tail > 1)
        return error_err(TEXT("lower-grouped-list"),
                         TEXT("a section has at most one `header` and one `footer`"), span, error);
    struct ast_node_list last = SUBLIST(children, children.count - tail, children.count);
    struct ast_node_list rows = SUBLIST(children, head, children.count - tail);
    bool plain = slice_is(style, "plain");
    // The margin below a conditional footer, or below the rows without it, is an empty
    // box's: it collapses with the footer's own and through the section. An authored
    // margin of the section replaces both.
    bool has_spaces = !plain && last.count > 0 && !grouped_section_authors_bottom(&class, attrs);
    // A windowed host gives each section a slot, where an empty box's margin collapses with
    // nothing. The section takes the margin by the footer's own conditions.
    struct ast_node_x2 spaces = {};
    if (has_spaces) {
        struct slice metrics[2] = {TEXT("section-bottom-footer"),
                                   inset_sheet_gap(list, TEXT("section-bottom"))};
        for (uint32_t i = 0; i < 2; i++) {
            struct ast_attr_list spacing = {};
            PUSH(&spacing, grouped_m(TEXT("margin-bottom"), metrics[i], span));
            spaces.at[i] = (struct ast_node){
                .kind = AST_NODE_ELEMENT,
                .element = {
                    .tag = TEXT("view"), .attrs = spacing, .span = span, .instance = node->element.instance}};
        }
    }
    const struct ast_node_x2 *boxes = has_spaces && !list.windowed ? &spaces : nullptr;
    struct ast_node_option conditional = {};
    if (last.count > 0)
        conditional = messages_conditional_footer(&last.at[0], boxes, declaration_arms);
    bool moved = conditional.some && boxes;
    struct expr_option shown = {};
    if (list.windowed && conditional.some && has_spaces) {
        struct expr_option footer_shown = messages_footer_shown(&last.at[0], declaration_arms);
        if (!footer_shown.some)
            return error_err(TEXT("lower-grouped-list"),
                             TEXT("a `virtualized` list reads from the section whether this `footer` has a "
                                  "text, and here a condition inside a component with a `state`, `resource` "
                                  "or `mutation` decides it: move that condition out of the component, or "
                                  "give the component a `text` for every case"),
                             ast_node_span(&last.at[0]), error);
        // In a slot, a margin inside the section adds to the section's own.
        struct syntax_span margin = {};
        if (grouped_section_spaced(&class, last, &margin))
            return error_err(TEXT("lower-grouped-list"),
                             TEXT("in a `virtualized` list, a `footer` that comes and goes leaves the space "
                                  "below it to its section: use `padding-bottom` in the `footer`, or set "
                                  "`margin-bottom` on the `section`"),
                             margin, error);
        shown = footer_shown;
    }
    EACH (row, rows) {
        struct stray_option stray = cell_stray_label(row);
        if (stray.some)
            return error_err(TEXT("lower-grouped-list"), messages_stray_message(&stray.value),
                             stray.value.span, error);
    }
    for (uint32_t i = 0; i < head; i++) {
        if (!grouped_section_check_label(&children.at[i], error))
            return false;
    }
    if (!conditional.some) {
        for (uint32_t i = 0; i < last.count; i++) {
            if (!grouped_section_check_label(&last.at[i], error))
                return false;
        }
    }
    // The space around a section is the platform's: UIKit opens an inset or
    // grouped list whose first section has no header with a deeper gap and
    // leaves none beside a header or a footer, whose own padding is the
    // space; the Mac's form spaces a header and a footer by the section. A
    // plain list's sections meet.
    struct ast_attr_list sheet = {};
    if (plain) {
        PUSH(&sheet, grouped_n(TEXT("margin-top"), 0.0, span));
        PUSH(&sheet, grouped_n(TEXT("margin-bottom"), 0.0, span));
    } else {
        struct slice top;
        if (head == 1 && first)
            top = TEXT("section-top-header-first");
        else if (head == 1)
            top = TEXT("section-top-header");
        else if (first)
            top = TEXT("section-top-first");
        else
            top = inset_sheet_gap(list, TEXT("section-top"));
        struct ast_attr bottom;
        if (moved) {
            bottom = grouped_n(TEXT("margin-bottom"), 0.0, span);
        } else if (shown.some) {
            struct expr value = {
                .kind = EXPR_TERNARY,
                .ternary = {.condition = BOX(shown.value),
                            .yes = BOX(grouped_mv(TEXT("section-bottom-footer"), span)),
                            .no = BOX(grouped_mv(inset_sheet_gap(list, TEXT("section-bottom")), span)),
                            .span = span}};
            bottom = grouped_attr(TEXT("margin-bottom"), value, span);
        } else if (tail == 1) {
            bottom = grouped_m(TEXT("margin-bottom"), TEXT("section-bottom-footer"), span);
        } else {
            bottom = grouped_m(TEXT("margin-bottom"), inset_sheet_gap(list, TEXT("section-bottom")), span);
        }
        PUSH(&sheet, grouped_m(TEXT("margin-top"), top, span));
        PUSH(&sheet, bottom);
        // Where a platform's form has a widest (the Mac's, centred),
        // the section is that wide at most; no row elsewhere.
        PUSH(&sheet, grouped_m(TEXT("width"), TEXT("section-width"), span));
        PUSH(&sheet, grouped_m(TEXT("max-width"), TEXT("section-max-width"), span));
        PUSH(&sheet, grouped_m(TEXT("margin-left"), TEXT("section-margin-inline"), span));
        PUSH(&sheet, grouped_m(TEXT("margin-right"), TEXT("section-margin-inline"), span));
    }
    // `background-color="transparent"` on a section drops its card (§6.2), as
    // Signal's profile and conversation headers sit on the list's background
    // (UIKit's clear cell background). Only that literal: a coloured card or
    // a class's background would draw differently on iOS, which keeps the
    // system's card.
    struct ast_attr_list own = grouped_class_rows_own(&class, attrs);
    bool cardless = false;
    EACH (a, own) {
        if (!slice_equal(a->name, TEXT("background-color")))
            continue;
        if (a->value.kind == EXPR_STR && slice_is(a->value.str.text, "transparent")) {
            cardless = true;
        } else {
            return error_err(TEXT("lower-grouped-list"),
                             TEXT("a section's `background-color` is the literal `\"transparent\"`, which "
                                  "drops its card; the system draws the card otherwise"),
                             a->span, error);
        }
    }
    if (cardless) {
        EACH (a, own) {
            if (slice_equal(a->name, TEXT("class")))
                return error_err(TEXT("lower-grouped-list"),
                                 TEXT("a section without its card takes no `class`: a class's background "
                                      "would show through"),
                                 a->span, error);
        }
    }
    // The platform lays a section out: UIKit's list draws its rows one
    // under another across the card, whatever the kernel would make of a
    // section laid out otherwise. What it draws of the section's own layout
    // is the space above and below it and whether it shows; its text styles
    // reach the rows as they do in any box.
    struct slice_ast_attr_list_pair_option expanded = {};
    if (!grouped_class_rows_expand(&class, own, &expanded, error))
        return false;
    struct ast_attr_list classed = expanded.some ? expanded.value.second : (struct ast_attr_list){};
    struct ast_attr_list authored = {};
    EXTEND(&authored, ast_attr_list_clone(classed));
    EXTEND(&authored, ast_attr_list_clone(own));
    bool has_shadows = false;
    struct syntax_span first_shadow = {};
    EACH (a, authored) {
        if (!shadow_is_shadow(a))
            continue;
        if (!has_shadows)
            first_shadow = a->span;
        has_shadows = true;
    }
    if (cardless && has_shadows)
        return error_err(
            TEXT("lower-grouped-list"),
            TEXT("a section without its card takes no `box-shadow`: the shadow belongs to the card"),
            first_shadow, error);
    EACH (a, own) {
        if (!grouped_section_all_drawn(a))
            return error_err(
                TEXT("lower-grouped-list"),
                format(
                    "a grouped list's section is laid out by the platform, its rows one under another across "
                    "the card, so its `{}` would place the rows where the native list cannot draw them; a "
                    "section takes only `margin-top`, `margin-bottom` and `display=\"none\"` of its own "
                    "layout: leave the rest to the list, or lay the rows out in a `column` of your own",
                    a->name),
                a->span, error);
    }
    EACH (a, classed) {
        if (!grouped_section_all_drawn(a))
            return error_err(
                TEXT("lower-grouped-list"),
                format(
                    "a grouped list's section is laid out by the platform, its rows one under another across "
                    "the card, so its `{}` would place the rows where the native list cannot draw them; a "
                    "section takes only `margin-top`, `margin-bottom` and `display=\"none\"` of its own "
                    "layout: leave the rest to the list, or lay the rows out in a `column` of your own",
                    a->name),
                a->span, error);
    }
    EACH (a, attrs) {
        if (slice_equal(a->name, TEXT("background-color")) || shadow_moves_to_card(a))
            continue;
        if (has_shadows && slice_equal(a->name, TEXT("transition")))
            PUSH(&sheet, shadow_transition(a, false));
        else
            PUSH(&sheet, ast_attr_clone(a));
    }
    PUSH(&sheet, shadow_mark(false, span));
    // Plain rows use the list's ground, as UIKit's plain cells and AppKit's table rows do.
    struct ast_attr_list group = {};
    if (cardless)
        PUSH(&group, grouped_s(TEXT("background-color"), TEXT("transparent"), span));
    else if (plain)
        PUSH(&group, grouped_m(TEXT("background-color"), TEXT("ground-plain"), span));
    else
        PUSH(&group, grouped_m(TEXT("background-color"), TEXT("card-fill"), span));
    // An inset card's edge where the platform draws one (the web's, on the
    // page's own ground), and a grouped card's at its top and bottom.
    if (slice_is(style, "inset-grouped") && !cardless) {
        PUSH(&group, grouped_m(TEXT("border-width"), TEXT("card-edge-width"), span));
        PUSH(&group, grouped_m(TEXT("border-style"), TEXT("card-edge-style"), span));
        PUSH(&group, grouped_m(TEXT("border-color"), TEXT("separator"), span));
    }
    if (slice_is(style, "grouped") && !cardless) {
        PUSH(&group, grouped_m(TEXT("border-top-width"), TEXT("edge-width"), span));
        PUSH(&group, grouped_m(TEXT("border-bottom-width"), TEXT("edge-width"), span));
        PUSH(&group, grouped_s(TEXT("border-top-style"), TEXT("solid"), span));
        PUSH(&group, grouped_s(TEXT("border-bottom-style"), TEXT("solid"), span));
        PUSH(&group, grouped_m(TEXT("border-color"), TEXT("separator"), span));
    }
    // An inset list's card stands in from the list's edges. A grouped
    // list's runs edge to edge where the platform has that shape (UIKit's);
    // where it has one shape for both (the Mac's form), its inset and its
    // corners are the inset list's, and are no row elsewhere.
    struct slice edge = {};
    struct slice radius = {};
    struct slice shape = {};
    bool has_edge = false;
    if (slice_is(style, "inset-grouped")) {
        edge = TEXT("card-inset");
        radius = TEXT("card-radius");
        shape = TEXT("card-corner-shape");
        has_edge = true;
    } else if (slice_is(style, "grouped")) {
        edge = TEXT("edge-inset");
        radius = TEXT("edge-radius");
        shape = TEXT("edge-corner-shape");
        has_edge = true;
    }
    if (has_edge) {
        PUSH(&group, inset_sheet_margin(list, TEXT("margin-left"), edge, span));
        PUSH(&group, inset_sheet_margin(list, TEXT("margin-right"), edge, span));
    }
    // No card, no card corners to clip a header image to; their curve is the platform's.
    if (has_edge && !cardless) {
        PUSH(&group, grouped_m(TEXT("border-radius"), radius, span));
        PUSH(&group, grouped_m(TEXT("corner-shape"), shape, span));
    }
    // Where a platform's separator stands between two rows and takes no
    // height from either (the Mac's), the rows are that far apart and the
    // separator is drawn in the gap; no row elsewhere, where it is drawn at
    // the foot of the row above it.
    if (!cardless)
        PUSH(&group, grouped_m(TEXT("row-gap"), TEXT("separator-gap"), span));
    PUSH(&group, grouped_s(TEXT("overflow"), TEXT("hidden"), span));
    // The card casts the shadow; the section also contains its header and footer.
    if (has_shadows) {
        EXTEND(&group, shadow_card(attrs, authored));
        PUSH(&group, shadow_mark(true, span));
    }
    struct grouped_class_rows row_class = class;
    row_class.follow =
        cardless ? TITLE_FOLLOW_NEVER
                 : title_follow_on(class.cx ? class.cx->shortcut_platform : (struct slice_option){}, style);
    struct grouped_section_row row_call = {!cardless, row_class};
    struct ast_node_list body = {};
    EACH (r, rows) {
        struct ast_node styled;
        if (!cell_over(r, grouped_section_styled, &row_call, &styled, error))
            return false;
        PUSH(&body, styled);
    }
    struct ast_node_list children_out = {};
    for (uint32_t i = 0; i < head; i++)
        PUSH(&children_out, grouped_section_label(list, &children.at[i], false));
    PUSH(&children_out, ((struct ast_node){.kind = AST_NODE_ELEMENT,
                                           .element = {.tag = TEXT("column"),
                                                       .attrs = group,
                                                       .children = body,
                                                       .span = span,
                                                       .instance = node->element.instance}}));
    const struct ast_node *footer =
        conditional.some ? &conditional.value : (last.count ? &last.at[0] : nullptr);
    if (footer) {
        struct ast_node footer_out;
        if (!cell_over(footer, grouped_section_footer, &list, &footer_out, error))
            return false;
        PUSH(&children_out, footer_out);
    }
    *out = (struct ast_node){.kind = AST_NODE_ELEMENT,
                             .element = {.tag = tag,
                                         .positional = expr_list_clone(node->element.positional),
                                         .attrs = sheet,
                                         .children = children_out,
                                         .span = span,
                                         .instance = node->element.instance}};
    return true;
}

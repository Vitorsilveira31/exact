// contract/lower/src/grouped/part.rs
#include "../lower.h"

// part.rs:44-49
size_t count_low(const struct count *self) {
    if (self->kind == COUNT_KNOWN)
        return self->known;
    return self->cond.second < self->cond.third ? self->cond.second : self->cond.third;
}

// part.rs:53-57
bool part_artwork(const struct ast_node *node, struct grouped_class_rows class) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    struct ast_attr_list written = grouped_class_rows_written(&class, node->element.attrs);
    bool width = false;
    EACH (a, written)
        width |= slice_is(a->name, "width");
    return width && !cell_worded(node);
}

// The grow of a title (`true`) or of a later text, which grows nothing.
static struct expr part_grow(struct part_place at, bool title, struct syntax_span span) {
    if (title)
        return at.grow(at.grow_context);
    return (struct expr){EXPR_NUMBER, .number = {0.0, span}};
}

// The colour of a title (`true`, the row's ink) or of a later text (the secondary label).
static struct expr part_colour(struct part_place at, bool title, struct syntax_span span) {
    if (title)
        return at.tint(at.tint_context, (struct expr){EXPR_STR, .str = {GROUPED_LABEL, span}});
    return (struct expr){EXPR_STR, .str = {SECONDARY, span}};
}

// `c ? a : b`.
static struct expr part_choose(const struct expr *c, struct expr a, struct expr b, struct syntax_span span) {
    struct expr condition = expr_clone(c);
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(condition), BOX(a), BOX(b), span}};
}

// The minimum width a text takes, unless the field beside its label keeps its width.
static struct ast_attr_option part_squeeze(struct part_place at, struct syntax_span span) {
    if (at.field.some)
        return (struct ast_attr_option){};
    return (struct ast_attr_option){true, grouped_n(TEXT("min-width"), 0.0, span)};
}

// A `button` whose only child is the `info.circle` symbol.
static bool part_info_circle(struct lower_cx *cx, const struct ast_node *child) {
    struct ast_node_list children = child->element.children;
    if (children.count != 1)
        return false;
    struct slice_option sym = grouped_symbol(cx, &children.at[0]);
    return sym.some && (slice_is(sym.value, "info.circle") || slice_is(sym.value, "info.circle.fill"));
}

// part.rs:59-347
struct ast_node part(const struct ast_node *child, struct part_place at, struct count *texts) {
    if (child->kind == AST_NODE_WHEN) {
        struct count start = {COUNT_KNOWN, .known = count_low(texts)};
        *texts = start;
        struct ast_node_list then = {};
        EACH (c, child->when.then)
            PUSH(&then, part(c, at, texts));
        struct count after_then = REPLACE(texts, start);
        struct ast_node_list otherwise = {};
        EACH (c, child->when.otherwise)
            PUSH(&otherwise, part(c, at, texts));
        struct count after_otherwise = *texts;
        if (after_then.kind == COUNT_KNOWN && after_otherwise.kind == COUNT_KNOWN) {
            if (after_then.known == after_otherwise.known)
                *texts = after_then;
            else
                *texts = (struct count){COUNT_COND, .cond = {expr_clone(&child->when.cond), after_then.known,
                                                             after_otherwise.known}};
        } else {
            *texts = (struct count){COUNT_KNOWN, .known = count_low(&after_then) < count_low(&after_otherwise)
                                                              ? count_low(&after_then)
                                                              : count_low(&after_otherwise)};
        }
        return (struct ast_node){AST_NODE_WHEN, .when = {child->when.tag, expr_clone(&child->when.cond), then,
                                                         otherwise, child->when.span}};
    }
    if (child->kind == AST_NODE_MATCH) {
        // A `match` has no condition to choose by: its arms count the
        // fewer, and a symbol in first place there is not a leading one.
        struct part_place inner = at;
        inner.i = at.i == 0 ? SIZE_MAX : at.i;
        struct count start = {COUNT_KNOWN, .known = count_low(texts)};
        *texts = start;
        struct ast_node_list arm = {};
        EACH (c, child->match.some.second)
            PUSH(&arm, part(c, inner, texts));
        struct count after_some = REPLACE(texts, start);
        struct ast_node_list none = {};
        EACH (c, child->match.none)
            PUSH(&none, part(c, inner, texts));
        size_t some_low = count_low(&after_some), none_low = count_low(texts);
        *texts = (struct count){COUNT_KNOWN, .known = some_low < none_low ? some_low : none_low};
        return (struct ast_node){AST_NODE_MATCH, .match = {child->match.tag,
                                                           expr_clone(&child->match.subject),
                                                           {child->match.some.first, arm},
                                                           none,
                                                           child->match.span}};
    }
    if (child->kind != AST_NODE_ELEMENT)
        return ast_node_clone(child);

    struct slice tag = child->element.tag;
    struct syntax_span span = child->element.span;
    struct slice_option sym = grouped_symbol(at.class.cx, child);
    bool known_none = texts->kind == COUNT_KNOWN && texts->known == 0;

    // LLP 1116.021 D4: the button that holds the title is the title.
    if (at.titled) {
        *texts = (struct count){COUNT_KNOWN, .known = 1};
        return title_face(child);
    }
    // The leading symbol: at the row's inset, in UIKit's cell and the
    // Mac's form alike, its text after it. Its tint is the platform's too.
    if (slice_is(tag, "image") && sym.some && at.i == 0 && !grouped_accessory(sym.value).some) {
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_m(TEXT("width"), TEXT("symbol-width"), span));
        PUSH(&sheet, grouped_m(TEXT("height"), TEXT("symbol-height"), span));
        PUSH(&sheet, grouped_s(TEXT("object-fit"), TEXT("contain"), span));
        PUSH(&sheet, grouped_m(TEXT("margin-right"), TEXT("symbol-gap"), span));
        PUSH(&sheet, grouped_n(TEXT("flex-shrink"), 0.0, span));
        PUSH(&sheet, grouped_m(TEXT("color"), TEXT("symbol-tint"), span));
        PUSH(&sheet, grouped_attr(TEXT("-exact-tint-color"),
                                  at.tint(at.tint_context, grouped_mv(TEXT("symbol-tint"), span)), span));
        return grouped_with(child, sheet);
    }
    if (slice_is(tag, "image") && sym.some && at.i == at.last && grouped_accessory(sym.value).some) {
        struct slice_option accessory = grouped_accessory(sym.value);
        bool check = slice_is(accessory.value, "checkmark");
        struct slice width = check ? TEXT("checkmark-width") : TEXT("chevron-width");
        struct slice height = check ? TEXT("checkmark-height") : TEXT("chevron-height");
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_m(TEXT("width"), width, span));
        PUSH(&sheet, grouped_m(TEXT("height"), height, span));
        PUSH(&sheet, grouped_s(TEXT("object-fit"), TEXT("contain"), span));
        PUSH(&sheet, grouped_m(TEXT("font-weight"), TEXT("accessory-weight"), span));
        PUSH(&sheet, grouped_n(TEXT("flex-shrink"), 0.0, span));
        // A checkmark's ink is the platform's: the tint in
        // UIKit's cell, the label's in the Mac's form. A
        // symbol is drawn in its `color` (LLP 1081 stage 2),
        // which a custom row's chevron or checkmark shows.
        if (check)
            PUSH(&sheet, grouped_m(TEXT("color"), TEXT("checkmark-tint"), span));
        else
            PUSH(&sheet, grouped_s(TEXT("color"), TERTIARY, span));
        return grouped_with(child, sheet);
    }
    // Not shown, not counted, as the kernel reads it (D4).
    if (slice_is(tag, "text") && inputs_hidden(child))
        return ast_node_clone(child);
    if (slice_is(tag, "text")) {
        // The first text is the title: it grows, in the row's colour;
        // a later one is the value, in the secondary colour.
        struct count snapshot = *texts;
        struct ast_attr_list sheet = {};
        struct count next;
        // Beside a field the title keeps its words' width, and the row
        // wraps instead (`field_beside_label`).
        if (snapshot.kind == COUNT_KNOWN) {
            if (snapshot.known == 0) {
                PUSH(&sheet, grouped_attr(TEXT("flex-grow"), part_grow(at, true, span), span));
                struct ast_attr_option squeeze = part_squeeze(at, span);
                if (squeeze.some)
                    PUSH(&sheet, squeeze.value);
            } else {
                PUSH(&sheet, grouped_attr(TEXT("color"), part_colour(at, false, span), span));
            }
            next = (struct count){COUNT_KNOWN, .known = snapshot.known + 1};
        } else {
            struct expr c = snapshot.cond.first;
            size_t a = snapshot.cond.second, b = snapshot.cond.third;
            // The callbacks run in the order of the Rust arguments: C leaves the order of arguments open.
            struct expr grow_then = part_grow(at, a == 0, span);
            struct expr grow_otherwise = part_grow(at, b == 0, span);
            PUSH(&sheet,
                 grouped_attr(TEXT("flex-grow"), part_choose(&c, grow_then, grow_otherwise, span), span));
            struct ast_attr_option squeeze = part_squeeze(at, span);
            if (squeeze.some)
                PUSH(&sheet, squeeze.value);
            struct expr colour_then = part_colour(at, a == 0, span);
            struct expr colour_otherwise = part_colour(at, b == 0, span);
            PUSH(&sheet,
                 grouped_attr(TEXT("color"), part_choose(&c, colour_then, colour_otherwise, span), span));
            next = (struct count){COUNT_COND, .cond = {c, a + 1, b + 1}};
        }
        if (at.counted && count_low(texts) == 0) {
            struct ast_attr_x3 cut = count_cut(span);
            for (uint32_t k = 0; k < 3; k++)
                PUSH(&sheet, cut.at[k]);
        }
        *texts = next;
        return grouped_with(child, sheet);
    }
    if (slice_is(tag, "button") && at.i == at.last && part_info_circle(at.class.cx, child)) {
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_s(TEXT("button-context"), TEXT("grouped-list detail accessory"), span));
        return grouped_with(child, sheet);
    }
    // A control beside the title, where the platform's form draws it
    // its own way (the Mac's: the small switch, a field's text at the
    // far edge); no row elsewhere.
    if (slice_is(tag, "input") && at.i == at.last && inputs_switch(child)) {
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_m(TEXT("-exact-control-size"), TEXT("switch-size"), span));
        return grouped_with(child, sheet);
    }
    // A text field beside its label is 8rem at the far edge, so the
    // fields of a section line up and the label, the author's `flex=1`
    // one too, keeps the rest; 8rem and a short label fit on one line up
    // to the largest size before the accessibility ones, and past it the
    // row wraps the field under the label. A date, time or menu keeps its
    // own width. Under the label either is as narrow as the line. An
    // author's `flex=1` on the field (the number-field recipe writes it)
    // grows it from the same basis: CSS's `1 1 0%` let the label squeeze
    // it to "…" at the accessibility sizes instead of wrapping.
    if (slice_is(tag, "input") && count_low(texts) >= 1 && inputs_text_field(child)) {
        struct ast_node_option grown = grouped_grown_field(child);
        struct ast_node base = grown.some ? grown.value : ast_node_clone(child);
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_m(TEXT("text-align"), TEXT("field-align"), span));
        PUSH(&sheet, grouped_n(TEXT("flex-grow"), 0.0, span));
        PUSH(&sheet, grouped_n(TEXT("flex-shrink"), 1.0, span));
        PUSH(&sheet, grouped_s(TEXT("flex-basis"), TEXT("8rem"), span));
        PUSH(&sheet, grouped_n(TEXT("min-width"), 0.0, span));
        return grouped_with(&base, sheet);
    }
    // An author's `flex=1` on a menu or date grows it from its own width, as on a text
    // field: from CSS's 0% basis the row never wrapped it under its label, and at the
    // accessibility sizes it took a sliver its title broke into letters in.
    if ((slice_is(tag, "input") || slice_is(tag, "select")) && count_low(texts) >= 1) {
        struct inputs_field_option kind = inputs_field_kind(child);
        if (kind.some && kind.value == INPUTS_FIELD_PICKER) {
            struct ast_node_option grown = grouped_grown_field(child);
            struct ast_node base = grown.some ? grown.value : ast_node_clone(child);
            struct ast_attr_list sheet = {};
            PUSH(&sheet, grouped_n(TEXT("min-width"), 0.0, span));
            return grouped_with(&base, sheet);
        }
    }
    if (slice_is(tag, "column") && at.stack)
        return cell_column(child, at.row_attrs, at.class);
    // Artwork before the title keeps the width its author gave it, as a symbol does.
    if ((slice_is(tag, "row") || slice_is(tag, "column") || slice_is(tag, "view") || slice_is(tag, "image"))
        && at.i < at.last && known_none && part_artwork(child, at.class)) {
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_n(TEXT("flex-shrink"), 0.0, span));
        return grouped_with(child, sheet);
    }
    // A column around the title's one text is the title, as a stack of lines is: a text
    // after it is the value at the far edge, not a second title sharing the row's room.
    if (!at.stack && known_none && cell_one_line(child)) {
        *texts = (struct count){COUNT_KNOWN, .known = 1};
        if (value_sized(child))
            return ast_node_clone(child);
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_attr(TEXT("flex-grow"), at.grow(at.grow_context), span));
        PUSH(&sheet, grouped_n(TEXT("min-width"), 0.0, span));
        return grouped_with(child, sheet);
    }
    if (!at.stack && cell_stacks(child)) {
        struct ast_attr_list margins = {};
        if (at.lines) {
            PUSH(&margins, grouped_m(TEXT("margin-top"), TEXT("lines-padding-block"), span));
            PUSH(&margins, grouped_m(TEXT("margin-bottom"), TEXT("lines-padding-block"), span));
        }
        // LLP 1116.020 D5: a stack before any text is the title, and grows as a title
        // does, so a text after it is the value at the far edge (`RowText` straight in a
        // section drew it mid-row). A stack its author sized is laid out as written:
        // three `flex=1` columns of figures keep CSS's `min-width: auto`, and a first one
        // given `min-width: 0` here was squeezed under its caption's width at the largest
        // text size.
        if (known_none) {
            if (!value_sized(child)) {
                PUSH(&margins, grouped_attr(TEXT("flex-grow"), at.grow(at.grow_context), span));
                PUSH(&margins, grouped_n(TEXT("min-width"), 0.0, span));
            }
            *texts = (struct count){COUNT_KNOWN, .known = 1};
        }
        // A control's lines are its label, in its own colour.
        if (slice_is(tag, "button") || slice_is(tag, "link"))
            return grouped_with(child, margins);
        return lines_stack_of_lines(child, margins);
    }
    // The row's one part, a box the author laid its content out in (a button's face in a
    // `row`), fills the cell, as a hand-built cell pins its stack to its content view's
    // edges. As wide as its content, a bar in it was a share of its label's width.
    if ((slice_is(tag, "row") || slice_is(tag, "column") || slice_is(tag, "view")) && at.i == 0
        && at.last == 0 && !value_sized(child)) {
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_attr(TEXT("flex-grow"), at.grow(at.grow_context), span));
        PUSH(&sheet, grouped_n(TEXT("min-width"), 0.0, span));
        return grouped_with(child, sheet);
    }
    // A box its author grows (`flex=1`) before any text is the title, the text after it
    // the value: as a second title, water-tracker's "Goal met" squeezed its bar.
    if ((slice_is(tag, "row") || slice_is(tag, "column") || slice_is(tag, "view")) && known_none
        && value_grows(child)) {
        *texts = (struct count){COUNT_KNOWN, .known = 1};
        return ast_node_clone(child);
    }
    return ast_node_clone(child);
}

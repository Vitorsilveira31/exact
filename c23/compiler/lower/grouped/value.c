// contract/lower/src/grouped/value.rs
#include "../lower.h"

#define BUTTON_TITLE_BASIS TEXT("9rem")

static bool value_worded_button(const struct ast_node *node);
static struct ast_attr_list value_sized_by_box(struct ast_node *title, struct grouped_class_rows class,
                                               const struct ast_attr *basis, struct syntax_span span);

// The sizes a box takes from its title, and the margins it may take as well.
static const struct slice VALUE_SIZES[] = {TEXT("flex-grow"), TEXT("flex-shrink"), TEXT("flex-basis"),
                                           TEXT("min-width")};
static const struct slice VALUE_OVER[] = {TEXT("flex-grow"), TEXT("flex-shrink"), TEXT("flex-basis"),
                                          TEXT("min-width"), TEXT("margin-top"),  TEXT("margin-bottom")};

// The row that holds a title and its value.
static struct ast_node value_row(struct ast_attr_list attrs, struct ast_node_list children,
                                 struct syntax_span span, uint32_t instance) {
    return (struct ast_node){
        .kind = AST_NODE_ELEMENT,
        .element = {
            .tag = TEXT("row"), .attrs = attrs, .children = children, .span = span, .instance = instance}};
}

// Whether node `k` is an element named `tag`.
static bool value_tag_is(struct ast_node_list nodes, size_t k, struct slice tag) {
    return nodes.at[k].kind == AST_NODE_ELEMENT && slice_equal(nodes.at[k].element.tag, tag);
}

// The first node from `from` on that is shown.
static struct size_option value_shown(struct ast_node_list nodes, size_t from) {
    for (size_t k = from; k < nodes.count; k++)
        if (!inputs_hidden(&nodes.at[k]))
            return (struct size_option){true, k};
    return (struct size_option){};
}

// Whether node `k` has `before` texts before it and one more after it.
static bool value_counted(struct count_count_pair_list counts, size_t k, size_t before) {
    return counts.at[k].first.kind == COUNT_KNOWN && counts.at[k].second.kind == COUNT_KNOWN
           && counts.at[k].first.known == before && counts.at[k].second.known == before + 1;
}

// The first node that `value_counted` accepts.
static struct size_option value_first_counted(struct count_count_pair_list counts, uint32_t count,
                                              size_t before) {
    for (uint32_t k = 0; k < count; k++)
        if (value_counted(counts, k, before))
            return (struct size_option){true, k};
    return (struct size_option){};
}

// The texts that node `k` shows, fewest and most.
static struct size_size_pair_option value_texts(struct ast_node_list nodes, size_t k) {
    return cell_text_lines((struct ast_node_list){&nodes.at[k], 1, 1});
}

// The value can be there only sometimes, as a progress bar's "Goal met" is.
static bool value_second(struct ast_node_list nodes, struct count_count_pair_list counts, size_t k) {
    struct size_size_pair_option lines = value_texts(nodes, k);
    return !count_is(&nodes.at[k]) && lines.some && lines.value.second == 1
           && counts.at[k].first.kind == COUNT_KNOWN && counts.at[k].first.known == 1;
}

// Whether one of `nodes` is a field's label.
static bool value_labelled(struct ast_node_list nodes) {
    for (uint32_t i = 0; i < nodes.count; i++)
        if (inputs_field_kind(&nodes.at[i]).some)
            return true;
    return false;
}

// Whether some attribute of `list` is `name`.
static bool value_has(struct ast_attr_list list, struct slice name) {
    for (uint32_t i = 0; i < list.count; i++)
        if (slice_equal(list.at[i].name, name))
            return true;
    return false;
}

// Whether some attribute of `list` satisfies `f`.
static bool value_any(struct ast_attr_list list, bool (*f)(const struct ast_attr *a)) {
    for (uint32_t i = 0; i < list.count; i++)
        if (f(&list.at[i]))
            return true;
    return false;
}

static bool value_margin(const struct ast_attr *a) {
    return slice_starts(a->name, TEXT("margin"));
}

static bool value_growing(const struct ast_attr *a) {
    struct bool_option grow = value_growth(a);
    return grow.some && grow.value;
}

static bool value_named_width(const struct ast_attr *a) {
    return slice_is(a->name, "width");
}

// The growth of the last attribute that says one.
static struct bool_option value_last_growth(struct ast_attr_list rows) {
    for (uint32_t i = rows.count; i-- > 0;) {
        struct bool_option grow = value_growth(&rows.at[i]);
        if (grow.some)
            return grow;
    }
    return (struct bool_option){};
}

// Whether the title and the value are laid out as the author's columns.
static bool value_columns(struct ast_attr_list rows, struct ast_attr_list values) {
    struct bool_option last = value_last_growth(rows);
    return (last.some && !last.value) || (value_any(rows, value_growing) && value_any(values, value_growing))
           || (value_any(rows, value_named_width) && value_any(values, value_named_width));
}

// The last attribute named `name`, or null.
static const struct expr *value_last(struct ast_attr_list rows, struct slice name) {
    for (uint32_t i = rows.count; i-- > 0;)
        if (slice_equal(rows.at[i].name, name))
            return &rows.at[i].value;
    return nullptr;
}

// The size that the box takes from a title, named as the sheet names it.
static struct ast_attr_option value_plain(struct slice name, const struct ast_attr *basis,
                                          struct syntax_span span) {
    if (slice_in(name, "flex-grow", "flex-shrink"))
        return (struct ast_attr_option){true, grouped_n(name, 1.0, span)};
    if (slice_is(name, "flex-basis"))
        return (struct ast_attr_option){true, basis ? *basis : grouped_s(name, TEXT("auto"), span)};
    if (slice_in(name, "min-width", "margin-top", "margin-bottom"))
        return (struct ast_attr_option){true, grouped_n(name, 0.0, span)};
    return (struct ast_attr_option){};
}

// Whether an attribute sizes the title in its box.
static bool value_sizing(const struct ast_attr *a, const struct ast_attr *basis, struct syntax_span span) {
    return slice_is(a->name, "flex") || value_plain(a->name, basis, span).some;
}

// Whether a title's attribute stays on the title; the others move to the row.
static bool value_stays(const struct ast_attr *a, struct ast_attr_list *attrs) {
    struct slice name;
    if (!slice_strip_prefix(a->name, GROUPED_MARK, &name)
        || !slice_in(name, "flex-basis", "flex-shrink", "max-width"))
        return true;
    PUSH(attrs, ast_attr_clone(a));
    return false;
}

// value.rs:33-123
// `parts` with the title and the value after it boxed, where `counts`
// (each part's texts before and after it) say the title is a `column` or a
// text, and the value the text straight after it. An `if` can choose either
// text. `align` is the `align-items` that the author gave the row. Two texts
// that both grow or both have a `width`, and a title that does not grow, are
// the author's layout.
struct ast_node_list value_boxed(struct ast_node_list children, struct ast_node_list parts,
                                 struct count_count_pair_list counts, struct grouped_class_rows class,
                                 struct ast_attr_option align, bool lines, struct expr grow,
                                 struct syntax_span span) {
    struct size_option found = value_first_counted(counts, children.count, 0);
    if (!found.some)
        return parts;
    size_t title = found.value;
    struct size_option shown_value = value_shown(children, title + 1);
    if (!shown_value.some)
        return parts;
    size_t value = shown_value.value;
    bool button = !value_shown(children, value + 1).some && value_worded_button(&children.at[value]);
    // The shown texts straight after the value: a lap's time and its total.
    size_t end = value, before = 2;
    struct size_option next = value_shown(children, end + 1);
    while (next.some && value_tag_is(children, next.value, TEXT("text"))
           && value_counted(counts, next.value, before)) {
        end = next.value;
        before++;
        next = value_shown(children, end + 1);
    }
    struct size_size_pair_option title_lines = value_texts(children, title);
    bool text = title_lines.some && title_lines.value.first == 1 && title_lines.value.second == 1;
    struct ast_attr_list rows = value_written(&children.at[title], class);
    // Two texts before a field are its labels, and that row wraps as a whole.
    if (!(button || value_second(children, counts, value))
        || !(value_tag_is(children, title, TEXT("column"))
             || (text
                 && (button || end > value
                     || (!value_labelled(children)
                         && !value_columns(rows, value_written(&children.at[value], class)))))))
        return parts;
    struct ast_node_list held = COPY(SUBLIST(parts, title, end + 1));
    REMOVE(&parts, title, end + 1 - title);
    struct ast_attr_option basis = {};
    if (button) {
        basis = (struct ast_attr_option){true, grouped_s(TEXT("flex-basis"), BUTTON_TITLE_BASIS, span)};
    } else if (text && value_cut(rows)) {
        // It gives way to the value, except at the accessibility sizes.
        basis = (struct ast_attr_option){true, grouped_n(TEXT("flex-basis"), 0.0, span)};
    }
    struct ast_attr_list moved =
        value_sized_by_box(&held.at[0], class, basis.some ? &basis.value : nullptr, span);
    uint32_t instance = held.at[0].kind == AST_NODE_ELEMENT ? held.at[0].element.instance : 0;
    struct ast_attr_list attrs = value_box_rows(grow, span, text && !button && end == value, class);
    if (lines && !value_any(moved, value_margin)) {
        PUSH(&attrs, grouped_m(TEXT("margin-top"), TEXT("lines-padding-block"), span));
        PUSH(&attrs, grouped_m(TEXT("margin-bottom"), TEXT("lines-padding-block"), span));
    }
    if (align.some)
        PUSH(&attrs, align.value);
    EXTEND(&attrs, moved);
    INSERT(&parts, title, value_row(attrs, held, span, instance));
    return parts;
}

// value.rs:21-24
// A `button` that holds a `text`: a labelled action, not a symbol alone.
static bool value_worded_button(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "button"))
        return false;
    EACH (child, node->element.children)
        if (child->kind == AST_NODE_ELEMENT && slice_is(child->element.tag, "text"))
            return true;
    return false;
}

// value.rs:125-129
// Whether the platform is UIKit for this value cell.
bool value_uikit(struct grouped_class_rows class) {
    return class.cx && (class.cx->ios_target || (!class.cx->named_host.some && !class.cx->web_target));
}

// value.rs:133-206
// In a UIKit value cell the symbol belongs to the label. Only the
// accessory stands beside both lines. A portable plan can run on UIKit.
void value_label(struct ast_node_list *parts, struct grouped_class_rows class, struct syntax_span span) {
    if (!value_uikit(class))
        return;
    struct size_option icon = value_shown(*parts, 0);
    if (!icon.some)
        return;
    if (!actions_leading(class.cx, &parts->at[icon.value]))
        return;
    struct size_option at = value_shown(*parts, icon.value + 1);
    if (!at.some)
        return;
    const struct ast_node *pair = &parts->at[at.value];
    if (pair->kind != AST_NODE_ELEMENT)
        return;
    struct size_size_pair_option lines = cell_text_lines(pair->element.children);
    if (!pair_marked(pair)
        && !(slice_is(pair->element.tag, "row") && syntax_span_equal(pair->element.span, span) && lines.some
             && lines.value.second == 2))
        return;
    struct ast_node symbol = parts->at[icon.value];
    REMOVE(parts, icon.value, 1);
    struct ast_node *pair_node = &parts->at[at.value - 1];
    struct ast_node_list *children = &pair_node->element.children;
    uint32_t instance = pair_node->element.instance;
    struct ast_node title = children->at[0];
    REMOVE(children, 0, 1);
    struct ast_attr_list attrs =
        LIST_OF(struct ast_attr_list, grouped_s(TEXT("display"), TEXT("flex"), span),
                grouped_s(TEXT("flex-direction"), TEXT("row"), span),
                grouped_s(TEXT("align-items"), TEXT("flex-start"), span),
                grouped_m(TEXT("gap"), TEXT("row-gap"), span), grouped_n(TEXT("flex-grow"), 1., span),
                grouped_n(TEXT("min-width"), 0., span));
    // The wrapping box measures the whole label against the value.
    struct ast_node title_node = title_starts_line(&title);
    if (title_node.kind == AST_NODE_ELEMENT)
        RETAIN(a, &title_node.element.attrs, value_stays(a, &attrs));
    struct ast_node_list row_children = LIST_OF(struct ast_node_list, symbol, title_node);
    INSERT(children, 0, value_row(attrs, row_children, span, instance));
    struct size_option value_at = value_shown(*children, 1);
    if (value_at.some)
        children->at[value_at.value] = title_starts_line(&children->at[value_at.value]);
}

// value.rs:209-230
// The box around a title and its value.
struct ast_attr_list value_box_rows(struct expr grow, struct syntax_span span, bool pair,
                                    struct grouped_class_rows class) {
    struct ast_attr_list rows = LIST_OF(
        struct ast_attr_list, grouped_s(TEXT("display"), TEXT("flex"), span),
        grouped_s(TEXT("flex-direction"), TEXT("row"), span),
        grouped_m(TEXT("flex-wrap"), TEXT("value-wrap"), span),
        grouped_s(TEXT("align-items"), TEXT("center"), span),
        grouped_m(TEXT("column-gap"), TEXT("value-gap"), span), grouped_attr(TEXT("flex-grow"), grow, span),
        grouped_n(TEXT("flex-shrink"), 1.0, span), grouped_n(TEXT("min-width"), 0.0, span));
    if (pair && value_uikit(class)) {
        // UIListContentConfiguration.valueCell() leaves four points between
        // the labels' fitted heights. The body's baseline spacing differs
        // from the height of a single line at accessibility sizes.
        PUSH(&rows, grouped_s(TEXT("line-height"), TEXT("normal"), span));
        PUSH(&rows, grouped_n(TEXT("row-gap"), 4., span));
    } else {
        PUSH(&rows, grouped_m(TEXT("row-gap"), TEXT("stack-gap"), span));
    }
    return rows;
}

// value.rs:233-238
// Whether an attribute says how wide its element is in its row.
bool value_width(const struct ast_attr *a) {
    return slice_in(a->name, "flex", "flex-grow", "flex-basis", "width", "min-width");
}

// value.rs:241-250
// What the author wrote on `node`, or on the texts that an `if` chooses from.
struct ast_attr_list value_written(const struct ast_node *node, struct grouped_class_rows class) {
    if (node->kind == AST_NODE_ELEMENT)
        return grouped_class_rows_written(&class, node->element.attrs);
    struct ast_attr_list out = {};
    EACH (kids, ast_node_child_lists(node))
        EACH (kid, *kids)
            EXTEND(&out, value_written(kid, class));
    return out;
}

// value.rs:253-259
// Whether a text with these rows is cut where it is longer than its line or lines.
bool value_cut(struct ast_attr_list rows) {
    const struct expr *white = value_last(rows, TEXT("white-space"));
    if (white && white->kind == EXPR_STR
        && (slice_is(white->str.text, "nowrap") || slice_is(white->str.text, "pre")))
        return true;
    const struct expr *clamp = value_last(rows, TEXT("line-clamp"));
    return clamp && clamp->kind != EXPR_NONE
           && !(clamp->kind == EXPR_STR && slice_is(clamp->str.text, "none"));
}

// value.rs:264-311
// Lets the title grow and wrap in its box, and returns the sizes that the
// author gave it, which the box takes. A text that an `if` chooses keeps its
// margins.
static struct ast_attr_list value_sized_by_box(struct ast_node *title, struct grouped_class_rows class,
                                               const struct ast_attr *basis, struct syntax_span span) {
    if (title->kind != AST_NODE_ELEMENT) {
        EACH (kids, ast_node_child_lists_mut(title))
            EACH (kid, **kids) {
                struct ast_attr_list moved = value_sized_by_box(kid, class, basis, span);
                RETAIN(a, &moved, value_margin(a));
                if (kid->kind == AST_NODE_ELEMENT)
                    EXTEND(&kid->element.attrs, moved);
            }
        return (struct ast_attr_list){};
    }
    struct ast_attr_list *attrs = &title->element.attrs;
    struct ast_attr_list moved = grouped_class_rows_classed(&class, *attrs);
    RETAIN(a, &moved, value_sizing(a, basis, span));
    struct ast_attr_list sheet = {};
    for (size_t i = 0; i < 4; i++) {
        struct ast_attr_option sized = value_plain(VALUE_SIZES[i], basis, span);
        if (sized.some && (!slice_is(VALUE_SIZES[i], "flex-basis") || basis))
            PUSH(&sheet, sized.value);
    }
    // A class outranks the sheet, so its sizes are written over.
    struct ast_attr_list over = {};
    for (size_t i = 0; i < 6; i++) {
        struct slice name = VALUE_OVER[i];
        if (!value_has(moved, name) && !(value_has(moved, TEXT("flex")) && slice_starts(name, TEXT("flex"))))
            continue;
        struct ast_attr_option sized = value_plain(name, basis, span);
        if (sized.some) {
            sized.value.name = slice_from(sized.value.name, GROUPED_MARK.length);
            PUSH(&over, sized.value);
        }
    }
    for (uint32_t i = 0; i < attrs->count; i++)
        if (value_sizing(&attrs->at[i], basis, span))
            PUSH(&moved, ast_attr_clone(&attrs->at[i]));
    RETAIN(a, attrs, !value_sizing(a, basis, span));
    EXTEND(&sheet, *attrs);
    *attrs = sheet;
    EXTEND(attrs, over);
    return moved;
}

// value.rs:314-316
// Whether the author wrote how wide `node` is in its row.
bool value_sized(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && value_any(node->element.attrs, value_width);
}

// value.rs:320-322
// Whether the author wrote that `node` grows in its row: a `flex` or
// `flex-grow` other than none or zero, or one computed.
bool value_grows(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && value_any(node->element.attrs, value_growing);
}

// value.rs:325-334
// Whether an attribute lets its element grow in its row; `None` for any other attribute.
struct bool_option value_growth(const struct ast_attr *a) {
    if (!slice_in(a->name, "flex", "flex-grow"))
        return (struct bool_option){};
    bool grows = true;
    if (a->value.kind == EXPR_NUMBER) {
        grows = a->value.number.value > 0.0;
    } else if (a->value.kind == EXPR_STR) {
        struct slice text = slice_trim(a->value.str.text);
        grows = !(slice_is(text, "none") || slice_starts(text, TEXT("0")));
    }
    return (struct bool_option){true, grows};
}

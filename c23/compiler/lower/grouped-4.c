// contract/lower/src/grouped.rs
#include "lower.h"

// Whether an attribute named `name` is among `attrs`.
static bool styled_has(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// The last attribute named `name` among `attrs`, or null.
static const struct ast_attr *styled_last(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// The closure `styled` passes as `tint`: a row's ink over a colour. A destructive row takes the
// platform's destructive ink, and a disabled one the tertiary label's.
struct styled_tint {
    struct ast_attr_list attrs;
    struct syntax_span span;
};

static struct expr styled_tint_ink(void *context, struct expr plain) {
    const struct styled_tint *t = context;
    struct expr ink = grouped_flagged(t->attrs, TEXT("destructive"),
                                      grouped_mv(TEXT("destructive-color"), t->span), plain, t->span);
    return grouped_by_flag(t->attrs, TEXT("disabled"), TERTIARY, ink, t->span);
}

// The closure `styled` passes as `title_grow`: the title grows to push a value to the far edge,
// unless it is a push button's, which is as wide as its words.
struct styled_title_grow {
    bool destructive;
    struct syntax_span span;
};

static struct expr styled_title_grow_value(void *context) {
    const struct styled_title_grow *g = context;
    if (g->destructive)
        return grouped_mv(TEXT("button-title-grow"), g->span);
    return (struct expr){.kind = EXPR_NUMBER, .number = {1.0, g->span}};
}

// grouped.rs:1097-1131
double grouped_summary(struct ast_attr_list *attrs, bool drawn, struct slice_option host,
                       struct syntax_span span) {
    bool cell = false;
    EACH (a, *attrs)
        if (slice_starts(a->name, GROUPED_MARK)) {
            cell = true;
            break;
        }
    // `grouped-row-gap` is the same on each host.
    double gap = cell ? 8.0 : 4.0;
    if (!cell) {
        struct ast_attr_list sheet = {};
        PUSH(&sheet, grouped_s(TEXT("text-align"), TEXT("start"), span));
        if (drawn) {
            PUSH(&sheet, grouped_s(TEXT("display"), TEXT("flex"), span));
            PUSH(&sheet, grouped_s(TEXT("flex-direction"), TEXT("row"), span));
            PUSH(&sheet, grouped_s(TEXT("align-items"), TEXT("center"), span));
            PUSH(&sheet, grouped_n(TEXT("gap"), gap, span));
        }
        // Android's smallest touch target, and WinUI's chevron button. Padding counts toward it.
        bool has_least = false;
        double least = 0;
        if (host.some && slice_is(host.value, "android")) {
            has_least = true;
            least = 48.0;
        } else if (host.some && drawn && slice_is(host.value, "windows")) {
            has_least = true;
            least = 32.0;
        }
        if (has_least) {
            PUSH(&sheet, grouped_s(TEXT("box-sizing"), TEXT("border-box"), span));
            PUSH(&sheet, grouped_n(TEXT("min-height"), least, span));
        }
        for (uint32_t i = 0; i < sheet.count; i++)
            INSERT(attrs, i, sheet.at[i]);
    }
    // A host centres a button's caption under a `direction` unless the alignment is written.
    struct slice align = format("{}text-align", GROUPED_MARK);
    EACH (a, *attrs)
        if (slice_equal(a->name, align))
            a->written = true;
    return gap;
}

// grouped.rs:1133-1411
struct ast_node grouped_styled(const struct ast_node *node, bool separated, struct grouped_class_rows class) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    const struct slice tag = node->element.tag;
    const struct ast_attr_list attrs = node->element.attrs;
    const struct ast_node_list children = node->element.children;
    const struct syntax_span span = node->element.span;
    struct ast_attr_list context = {};
    if (class.inspect || styled_has(attrs, REQUIRES))
        PUSH(&context, grouped_attr(TEXT("grouped-row"),
                                    (struct expr){.kind = EXPR_BOOL, .bool_ = {true, span}}, span));
    if (slice_is(tag, "button"))
        PUSH(&context, grouped_s(TEXT("button-context"), TEXT("grouped-list row"), span));
    if (slice_is(tag, "details"))
        return grouped_disclosed(node, separated, class, context);
    // A native button row (LLP 1069.011) is the platform's control: only
    // the rows a native button takes, and its face left alone.
    const struct ast_attr *appearance = styled_last(attrs, TEXT("appearance"));
    bool native =
        appearance && appearance->value.kind == EXPR_STR && slice_is(appearance->value.str.text, "auto");
    if (native) {
        struct ast_attr_list rows = context;
        EXTEND(&rows, native_row(span, native_margins_said(attrs)));
        return grouped_with(node, rows);
    }
    // A destructive row's ink is the platform's (red in UIKit's list, the
    // label's in the Mac's form, whose button says it); a disabled row is the
    // tertiary label's grey, its symbols too, as UIKit draws one
    // (`GroupedListIOS.swift`).
    struct styled_tint tint = {attrs, span};
    struct expr label = {.kind = EXPR_STR, .str = {GROUPED_LABEL, span}};
    // @ref LLP 1116.019 D6 — a `button` row that is an action cell (a title, a symbol before
    // it at most, nothing at its trailing edge) is in the platform's action ink: the tint in
    // UIKit's list, as `List { Button }` and a hand-built action cell draw it. The kernel
    // reads the same shape (`GroupedRow::action`). A row that says whether it is selected is
    // a choice, whose mark comes and goes: never one.
    bool choice = styled_has(attrs, TEXT("aria-selected"));
    bool acting = slice_is(tag, "button") && !choice && actions_action_cell(class.cx, children);
    struct expr ink = acting ? grouped_mv(TEXT("action-color"), span) : label;
    // A destructive `button` row's shape, where the platform's form shows
    // its push button: the button's height, its title at the button's
    // padding and no wider than its words, and `appearance`, which is how a
    // host is told the platform draws it. Elsewhere each is the row's own.
    // A button keeps one shape while the app runs: under a computed flag the
    // row keeps its own, and only its ink changes.
    const struct ast_attr *destructive_attr = styled_last(attrs, TEXT("destructive"));
    bool destructive = slice_is(tag, "button") && destructive_attr
                       && destructive_attr->value.kind == EXPR_BOOL && destructive_attr->value.bool_.value;
    // The row's content starts at its inset; a leading symbol stands there
    // and its text after it, where the line under the row starts too
    // (`Kernel::grouped_separator`), so an author's start padding moves all
    // three, the symbol's slot whole.
    struct expr start = grouped_mv(TEXT("row-inset"), span);
    // A `column` row keeps its direction (LLP 1116 D2): its children stack
    // as written, from the text's margin, centred in the cell's height, and
    // a subtitle cell's space above and below (on iOS 15, 52 high for one
    // line). One or two texts are the subtitle cell's lines, which the kernel
    // reads as one; anything else is the author's own layout.
    if (inputs_column_row(tag, attrs)) {
        bool stack = cell_lines(children);
        struct ast_attr_list rows = context;
        PUSH(&rows, grouped_s(TEXT("display"), TEXT("flex"), span));
        PUSH(&rows, grouped_s(TEXT("flex-direction"), TEXT("column"), span));
        PUSH(&rows, grouped_s(TEXT("justify-content"), TEXT("center"), span));
        PUSH(&rows, grouped_m(TEXT("gap"), stack ? TEXT("stack-gap") : TEXT("row-gap"), span));
        PUSH(&rows, grouped_s(TEXT("box-sizing"), TEXT("border-box"), span));
        PUSH(&rows, grouped_m(TEXT("min-height"), TEXT("stack-min-height"), span));
        PUSH(&rows, grouped_m(TEXT("padding-left"), TEXT("row-inset"), span));
        PUSH(&rows, grouped_m(TEXT("padding-right"), TEXT("row-padding-end"), span));
        PUSH(&rows, grouped_m(TEXT("padding-top"), TEXT("stack-padding-block"), span));
        PUSH(&rows, grouped_m(TEXT("padding-bottom"), TEXT("stack-padding-block"), span));
        PUSH(&rows, grouped_s(TEXT("font-size"), GROUPED_BODY, span));
        PUSH(&rows, grouped_attr(TEXT("color"), styled_tint_ink(&tint, label), span));
        PUSH(&rows, grouped_s(TEXT("text-align"), TEXT("start"), span));
        struct ast_attr_option sep = grouped_separator(separated, span);
        if (sep.some)
            PUSH(&rows, sep.value);
        EXTEND(&rows, ast_attr_list_clone(attrs));
        return (struct ast_node){.kind = AST_NODE_ELEMENT,
                                 .element = {.tag = tag,
                                             .positional = expr_list_clone(node->element.positional),
                                             .attrs = rows,
                                             .children = stack ? lines_stack_lines(children, attrs)
                                                               : ast_node_list_clone(children),
                                             .span = span,
                                             .instance = node->element.instance}};
    }
    bool stack = cell_text_stack(class.cx, children);
    // Where the row itself is padded (`row-padding-block`), a stack's own
    // `lines-padding-block` is zero; skip it when the author wrote row padding.
    bool lines = !stack
                 && !(styled_has(attrs, TEXT("padding")) || styled_has(attrs, TEXT("padding-block"))
                      || styled_has(attrs, TEXT("padding-top")) || styled_has(attrs, TEXT("padding-bottom")));
    struct expr row_height = grouped_mv(TEXT("row-min-height"), span);
    // A label beside a field: the row wraps, so where both do not fit (the accessibility text
    // sizes) the field goes under the label, as in a `Form`, rather than squeezing the label
    // to nothing.
    struct inputs_field_option field = inputs_field_beside_label(tag, children);
    struct ast_attr_list sheet = {};
    PUSH(&sheet, grouped_s(TEXT("display"), TEXT("flex"), span));
    PUSH(&sheet, grouped_s(TEXT("flex-direction"), TEXT("row"), span));
    PUSH(&sheet, grouped_s(TEXT("align-items"), TEXT("center"), span));
    PUSH(&sheet, grouped_m(TEXT("gap"), TEXT("row-gap"), span));
    if (destructive)
        PUSH(&sheet, grouped_m(TEXT("min-height"), TEXT("button-min-height"), span));
    else
        PUSH(&sheet, grouped_attr(TEXT("min-height"), row_height, span));
    EXTEND(&sheet, cell_row_padding(class.cx, attrs, children, class, span));
    PUSH(&sheet, grouped_s(TEXT("font-size"), GROUPED_BODY, span));
    PUSH(&sheet, grouped_attr(TEXT("color"), styled_tint_ink(&tint, ink), span));
    PUSH(&sheet, grouped_s(TEXT("text-align"), TEXT("start"), span));
    // A word longer than its line breaks rather than running over the
    // value beside it, as a UILabel's does.
    PUSH(&sheet, grouped_s(TEXT("overflow-wrap"), TEXT("break-word"), span));
    // The standard cell's labels hyphenate (UIListContentConfiguration's text has a
    // hyphenationFactor of 1, iOS 27: "Guest Ander-son"). An author's own content is a custom
    // cell's, whose UILabel's factor is 0: CSS's `manual`.
    if (cell_standard(class.cx, children))
        PUSH(&sheet, grouped_s(TEXT("hyphens"), TEXT("auto"), span));
    if (field.some)
        PUSH(&sheet, grouped_s(TEXT("flex-wrap"), TEXT("wrap"), span));
    // Its box: the card's width and its insets inside it. A destructive
    // row the platform's form shows as its push button (the Mac's) is that
    // button's box instead, at the row's inset and the button's padding.
    if (destructive) {
        PUSH(&sheet, grouped_m(TEXT("box-sizing"), TEXT("button-box-sizing"), span));
        PUSH(&sheet, grouped_m(TEXT("margin-left"), TEXT("button-margin-inline"), span));
        PUSH(&sheet, grouped_m(TEXT("margin-right"), TEXT("button-margin-inline"), span));
        PUSH(&sheet, grouped_m(TEXT("padding-left"), TEXT("button-padding-start"), span));
        PUSH(&sheet, grouped_m(TEXT("padding-right"), TEXT("button-padding-end"), span));
        PUSH(&sheet, grouped_m(TEXT("appearance"), TEXT("button-appearance"), span));
    } else {
        PUSH(&sheet, grouped_s(TEXT("box-sizing"), TEXT("border-box"), span));
        PUSH(&sheet, grouped_attr(TEXT("padding-left"), start, span));
        PUSH(&sheet, grouped_m(TEXT("padding-right"), TEXT("row-padding-end"), span));
    }
    // A card-less section's rows draw no separator (§6.2).
    struct ast_attr_option sep = grouped_separator(separated, span);
    if (sep.some)
        PUSH(&sheet, sep.value);
    struct ast_attr_option mark = actions_mark(slice_is(tag, "button"), acting, span);
    if (mark.some)
        PUSH(&sheet, mark.value);
    // The title grows to push a value to the far edge; a push button's is
    // as wide as its words.
    struct styled_title_grow title_grow = {destructive, span};
    struct count texts = {.kind = COUNT_KNOWN, .known = 0};
    // Positions among the shown parts: a part written `display="none"` is
    // not the leading or the trailing one (D4).
    size_t shown = 0;
    for (size_t k = 0; k < children.count; k++)
        if (!inputs_hidden(&children.at[k]))
            shown++;
    size_t last = shown ? shown - 1 : 0;
    size_t at_shown = 0;
    struct size_option titled = title_button(class.cx, children);
    bool counted = false;
    for (size_t k = 0; k < children.count; k++)
        if (count_is(&children.at[k])) {
            counted = true;
            break;
        }
    struct ast_node_list parts = {};
    struct count_count_pair_list counts = {};
    for (size_t k = 0; k < children.count; k++) {
        const struct ast_node *child = &children.at[k];
        size_t i = SIZE_MAX;
        if (!inputs_hidden(child))
            i = at_shown++;
        struct part_place at = {
            .i = i,
            .last = last,
            .stack = stack,
            .row_attrs = attrs,
            .class = class,
            .lines = lines,
            .field = field,
            .titled = titled.some && titled.value == k,
            .counted = counted,
            .tint = styled_tint_ink,
            .tint_context = &tint,
            .grow = styled_title_grow_value,
            .grow_context = &title_grow,
        };
        struct count before = count_clone(&texts);
        struct ast_node part_node = part(child, at, &texts);
        PUSH(&parts, part_node);
        struct count after = count_clone(&texts);
        struct count_count_pair pair = {before, after};
        PUSH(&counts, pair);
    }
    struct size_option line = title_line_start(children, class);
    if (line.some)
        parts.at[line.value] = title_starts_line(&parts.at[line.value]);
    struct ast_attr_list written = grouped_class_rows_written(&class, attrs);
    if (!cell_own_layout(written).some) {
        struct ast_attr_option align = {};
        EACH_BACK (a, written)
            if (slice_is(a->name, "align-items")) {
                align = (struct ast_attr_option){true, *a};
                break;
            }
        parts = value_boxed(children, parts, counts, class, align, lines,
                            styled_title_grow_value(&title_grow), span);
        value_label(&parts, class, span);
    }
    struct ast_attr_list rows = context;
    EXTEND(&rows, sheet);
    EXTEND(&rows, ast_attr_list_clone(attrs));
    struct ast_node_list kids = {};
    EACH (n, parts)
        PUSH(&kids, actions_disclosure(class.cx, n));
    return (struct ast_node){.kind = AST_NODE_ELEMENT,
                             .element = {.tag = tag,
                                         .positional = expr_list_clone(node->element.positional),
                                         .attrs = rows,
                                         .children = kids,
                                         .span = span,
                                         .instance = node->element.instance}};
}

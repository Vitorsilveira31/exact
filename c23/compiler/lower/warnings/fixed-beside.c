// contract/lower/src/warnings/fixed_beside.rs
#include "../lower.h"

static const struct slice FIXED_BESIDE_BOXES_1[] = {
    TEXT("view"),    TEXT("box"),    TEXT("column"),  TEXT("row"),   TEXT("nav"),
    TEXT("section"), TEXT("footer"), TEXT("article"), TEXT("aside"), TEXT("main"),
};
const struct slice_list FIXED_BESIDE_BOXES = {(void *)FIXED_BESIDE_BOXES_1, 10, 0};
static const struct slice FIXED_BESIDE_CONTROLS_1[] = {TEXT("button"), TEXT("link"), TEXT("input"),
                                                       TEXT("textarea"), TEXT("select")};
const struct slice_list FIXED_BESIDE_CONTROLS = {(void *)FIXED_BESIDE_CONTROLS_1, 5, 0};

static bool fixed_beside_holds_scroller(const struct ast_node *node);
static struct bool_option fixed_beside_controls_only(const struct ast_node *node);

// Whether a warning for this span is already in `out`.
static bool fixed_beside_warned(const struct lower_error_list *out, struct syntax_span span) {
    EACH (e, *out)
        if (slice_is(e->id, "lower-list-beside-fixed") && syntax_span_equal(e->span, span))
            return true;
    return false;
}

// Whether a node's last `width` is at most 48 pixels: a strip.
static bool fixed_beside_strip(struct ast_attr_list attrs) {
    const struct ast_attr *width = nullptr;
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_is(attrs.at[i].name, "width")) {
            width = &attrs.at[i];
            break;
        }
    if (!width)
        return false;
    if (width->value.kind == EXPR_NUMBER)
        return width->value.number.value <= 48.0;
    if (width->value.kind != EXPR_STR)
        return false;
    struct slice text = width->value.str.text;
    while (slice_ends(text, TEXT("px")))
        text = slice_to(text, text.length - 2);
    double pixels;
    return slice_f64(text, &pixels) && pixels <= 48.0;
}

// Whether the last row named `name` lets a node show: no such row, or one whose text is not
// one of the `excluded` values.
static bool fixed_beside_visible(struct ast_attr_ref_list rows, struct slice name,
                                 struct slice_list excluded) {
    const struct ast_attr *last = width_last(rows, name);
    return !last || (last->value.kind == EXPR_STR && !slice_list_has(excluded, last->value.str.text));
}

// fixed_beside.rs:29-44
void fixed_beside(struct slice_ast_attr_list_pair route, struct ast_node_list children,
                  struct style_decl_list styles, struct lower_error_list *out) {
    if (fixed_beside_across(route.first, route.second))
        return;
    // A route whose first child is no `header` has no bar to run the list under.
    struct ast_node_list after = warnings_after_metadata(children);
    const struct ast_node *first = FIRST(after);
    if (first && first->kind == AST_NODE_ELEMENT && !slice_is(first->element.tag, "header"))
        return;
    fixed_beside_walk(children, styles, out);
}

// fixed_beside.rs:48-99
void fixed_beside_walk(struct ast_node_list level, struct style_decl_list styles,
                       struct lower_error_list *out) {
    uint32_t i = 0;
    while (i < level.count && !fixed_beside_holds_scroller(&level.at[i]))
        i++;
    if (i == level.count)
        return;
    const struct ast_node *scroller = &level.at[i];
    for (uint32_t j = 0; j < level.count; j++) {
        if (j == i)
            continue;
        struct syntax_span_option span = fixed_beside_fixed(&level.at[j], styles);
        if (!span.some || fixed_beside_warned(out, span.value))
            continue;
        bool below = j > i;
        struct lower_error error = {
            TEXT("lower-list-beside-fixed"),
            format("this box stays put {} the list that scrolls this route, and holds more than controls (a "
                   "text, "
                   "an image or a fill), so on iOS the rows stop at it in a hard line where a hand-built "
                   "screen's "
                   "list scrolls under what is pinned over it, blurred by the scroll edge effect. Put what "
                   "it says "
                   "in the list (a section's `header` or `footer`, or the first row), or keep only buttons, "
                   "fields "
                   "and a tablist in it, unfilled: those the list runs under, faded and blurred where it "
                   "passes as "
                   "iOS does under a hand-built composer, so a field's text over it stays legible "
                   "(docs/recipes/list-rows.md)",
                   below ? TEXT("below") : TEXT("above")),
            span.value,
        };
        PUSH(out, error);
    }
    if (scroller->kind == AST_NODE_ELEMENT && slice_list_has(FIXED_BESIDE_BOXES, scroller->element.tag)
        && !fixed_beside_scrolls(scroller->element.tag, scroller->element.attrs)) {
        if (!fixed_beside_across(scroller->element.tag, scroller->element.attrs)) {
            fixed_beside_walk(scroller->element.children, styles, out);
        } else {
            bool beside = false;
            EACH (n, scroller->element.children)
                if (!fixed_beside_holds_scroller(n) && fixed_beside_beside(n, false, styles)) {
                    beside = true;
                    break;
                }
            if (beside) {
                struct lower_error error = {
                    TEXT("lower-list-beside-fixed"),
                    TEXT("the list that scrolls this route sits in a row beside another box, so on iOS it is "
                         "not "
                         "the route's own: its large title never collapses, and its rows stop above the "
                         "bottom bar "
                         "(a search field there) where a hand-built screen's list collapses the title and "
                         "runs under "
                         "the bar. Make the list the route's child after its `header`, and leave what stands "
                         "beside "
                         "it to the platform: a list whose sections are each headed by one letter has "
                         "UIKit's A–Z "
                         "index, and sections above the letters (Favorites) are left out of it"),
                    scroller->element.span,
                };
                PUSH(out, error);
            }
        }
    } else if (scroller->kind != AST_NODE_ELEMENT && scroller->kind != AST_NODE_USE
               && scroller->kind != AST_NODE_CHILDREN) {
        // Of an `if` or a `match`, each branch with a scroller (an empty
        // state's own is one): the others are shown instead.
        EACH (list, ast_node_child_lists(scroller))
            fixed_beside_walk(*list, styles, out);
    }
}

// fixed_beside.rs:103-108
bool fixed_beside_across(struct slice tag, struct ast_attr_list attrs) {
    struct slice_option direction = warnings_literal(attrs, TEXT("flex-direction"));
    if (direction.some)
        return slice_starts(direction.value, TEXT("row"));
    return slice_is(tag, "row") || warnings_computed(attrs, TEXT("flex-direction"));
}

// fixed_beside.rs:111-121
bool fixed_beside_in_flow(struct slice tag, struct ast_attr_list attrs, struct style_decl_list styles) {
    struct ast_attr_ref_list rows = {};
    struct ast_attr_ref_list_option styled = width_rows(attrs, styles);
    if (styled.some) {
        rows = styled.value;
    } else {
        EACH (attr, attrs)
            PUSH(&rows, attr);
    }
    return !slice_is(tag, "dialog") && !warnings_has(attrs, TEXT("popover"))
           && fixed_beside_visible(rows, TEXT("position"),
                                   LIST_OF(struct slice_list, TEXT("fixed"), TEXT("absolute")))
           && fixed_beside_visible(rows, TEXT("display"), LIST_OF(struct slice_list, TEXT("none")));
}

// fixed_beside.rs:126-154
bool fixed_beside_beside(const struct ast_node *node, bool sometimes, struct style_decl_list styles) {
    if (warnings_metadata(node))
        return false;
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return fixed_beside_in_flow(node->element.tag, node->element.attrs, styles)
               && (!sometimes || fixed_beside_strip(node->element.attrs));
    case AST_NODE_WHEN:
    case AST_NODE_MATCH:
    case AST_NODE_MATCH_ARMS:
        EACH (n, ast_node_children(node))
            if (fixed_beside_beside(*n, true, styles))
                return true;
        return false;
    case AST_NODE_EACH:
    case AST_NODE_LET:
    case AST_NODE_WITH_STYLE:
    case AST_NODE_SECTION:
        EACH (n, ast_node_children(node))
            if (fixed_beside_beside(*n, sometimes, styles))
                return true;
        return false;
    case AST_NODE_USE:
        return !sometimes;
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        return false;
    }
    UNREACHABLE("every node kind is listed");
}

// fixed_beside.rs:158-174
// A vertical scroller that takes the room it is given (a `list`, or a
// `scroll` not held sideways, with a `flex`), or a box or branch holding one.
static bool fixed_beside_holds_scroller(const struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT) {
        if (fixed_beside_scrolls(node->element.tag, node->element.attrs))
            return warnings_has(node->element.attrs, TEXT("flex"))
                   || warnings_has(node->element.attrs, TEXT("flex-grow"));
        if (!slice_list_has(FIXED_BESIDE_BOXES, node->element.tag))
            return false;
        EACH (n, node->element.children)
            if (fixed_beside_holds_scroller(n))
                return true;
        return false;
    }
    if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN)
        return false;
    EACH (n, ast_node_children(node))
        if (fixed_beside_holds_scroller(*n))
            return true;
    return false;
}

// fixed_beside.rs:176-178
bool fixed_beside_scrolls(struct slice tag, struct ast_attr_list attrs) {
    if (slice_is(tag, "list"))
        return true;
    struct slice_option overflow = warnings_literal(attrs, TEXT("overflow-y"));
    return slice_is(tag, "scroll") && !(overflow.some && slice_is(overflow.value, "hidden"));
}

// fixed_beside.rs:184-197
struct syntax_span_option fixed_beside_fixed(const struct ast_node *node, struct style_decl_list styles) {
    switch (node->kind) {
    case AST_NODE_ELEMENT: {
        if (slice_is(node->element.tag, "header")
            || warnings_has(node->element.attrs, TEXT("navigationSplit"))
            || !fixed_beside_in_flow(node->element.tag, node->element.attrs, styles))
            return (struct syntax_span_option){};
        struct bool_option only = fixed_beside_controls_only(node);
        if (!only.some || only.value)
            return (struct syntax_span_option){};
        return (struct syntax_span_option){true, ast_node_span(node)};
    }
    case AST_NODE_EACH:
    case AST_NODE_LET:
    case AST_NODE_WITH_STYLE:
    case AST_NODE_SECTION:
        EACH (n, ast_node_children(node)) {
            struct syntax_span_option span = fixed_beside_fixed(*n, styles);
            if (span.some)
                return span;
        }
        return (struct syntax_span_option){};
    default:
        return (struct syntax_span_option){};
    }
}

// fixed_beside.rs:201-228
// Whether a node holds only controls and unfilled boxes of them (LLP 1131
// D1); None where the compiler cannot tell.
static struct bool_option fixed_beside_controls_only(const struct ast_node *node) {
    if (warnings_metadata(node))
        return (struct bool_option){true, true};
    switch (node->kind) {
    case AST_NODE_ELEMENT: {
        struct slice_option role = warnings_literal(node->element.attrs, TEXT("role"));
        if (slice_list_has(FIXED_BESIDE_CONTROLS, node->element.tag)
            || (role.some && slice_is(role.value, "tablist")))
            return (struct bool_option){true, true};
        if (!slice_list_has(FIXED_BESIDE_BOXES, node->element.tag)
            || warnings_has(node->element.attrs, TEXT("background-color"))
            || warnings_has(node->element.attrs, TEXT("background")))
            return (struct bool_option){true, false};
        return fixed_beside_all(node);
    }
    // A reply preview above a composer may come and go.
    case AST_NODE_WHEN:
    case AST_NODE_MATCH:
    case AST_NODE_MATCH_ARMS: {
        struct bool_option only = fixed_beside_all(node);
        return only.some && only.value ? only : (struct bool_option){};
    }
    case AST_NODE_EACH:
    case AST_NODE_LET:
    case AST_NODE_WITH_STYLE:
    case AST_NODE_SECTION:
        return fixed_beside_all(node);
    case AST_NODE_EMPTY:
        return (struct bool_option){true, true};
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        return (struct bool_option){};
    }
    UNREACHABLE("every node kind is listed");
}

// fixed_beside.rs:230-240
struct bool_option fixed_beside_all(const struct ast_node *node) {
    struct bool_option answer = {true, true};
    EACH (n, ast_node_children(node)) {
        struct bool_option only = fixed_beside_controls_only(*n);
        if (only.some && !only.value)
            return (struct bool_option){true, false};
        if (!only.some)
            answer = (struct bool_option){};
    }
    return answer;
}

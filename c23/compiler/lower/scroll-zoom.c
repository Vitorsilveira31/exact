// contract/lower/src/scroll_zoom.rs
#include "lower.h"

static const struct slice PLACED_1[] = {TEXT("transform"), TEXT("translate"), TEXT("rotate"), TEXT("scale"),
                                        TEXT("gesture")};
static const struct slice_list PLACED = {(void *)PLACED_1, 5, 0};

// Keeps in `context` the first attribute of the walk that `PLACED` names.
static void scroll_zoom_see_placed(void *context, struct ast_attr_list attrs) {
    const struct ast_attr **placed = context;
    if (*placed)
        return;
    EACH (a, attrs)
        if (slice_list_has(PLACED, a->name)) {
            *placed = a;
            return;
        }
}

// scroll_zoom.rs:10-42
bool scroll_zoom_check(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                       struct syntax_span span, struct lower_error *error) {
    const struct ast_attr *zoom = nullptr;
    EACH (a, attrs)
        if (slice_equal(a->name, SCROLL_ZOOM_NAME)) {
            zoom = a;
            break;
        }
    if (!zoom)
        return true;
    if (!slice_is(tag, "scroll")) {
        struct slice message = format(
            "`{}` belongs on a `scroll`. Put a `scroll` with a height around this `{}` and write it there",
            SCROLL_ZOOM_NAME, tag);
        return error_err(TEXT("lower-attr-tag"), message, zoom->span, error);
    }
    if (!scroll_zoom_takes(&zoom->value)) {
        struct slice message = format("`{}` takes a number of at least 1, without quotes: `{}=4` lets the "
                                      "content grow to 4 times its size",
                                      SCROLL_ZOOM_NAME, SCROLL_ZOOM_NAME);
        return error_err(TEXT("lower-attr-value"), message, zoom->span, error);
    }
    if (scroll_zoom_most(children) != 1) {
        struct slice message = format("`{}` zooms one child. Put the photo alone in the `scroll`, or put "
                                      "everything that zooms in one `column`",
                                      SCROLL_ZOOM_NAME);
        return error_err(TEXT("lower-scroll-zoom-child"), message, span, error);
    }
    const struct ast_attr *placed = nullptr;
    scroll_zoom_each(children, scroll_zoom_see_placed, &placed);
    if (placed) {
        struct slice message = format("`{}` moves and scales this element, so `{}` cannot be on it. Put it "
                                      "on an element inside, or remove `{}`",
                                      SCROLL_ZOOM_NAME, placed->name, SCROLL_ZOOM_NAME);
        return error_err(TEXT("lower-scroll-zoom-child"), message, placed->span, error);
    }
    return true;
}

// scroll_zoom.rs:45-51
bool scroll_zoom_takes(const struct expr *value) {
    if (value->kind == EXPR_STR)
        return false;
    if (value->kind == EXPR_TERNARY)
        return scroll_zoom_takes(value->ternary.yes) && scroll_zoom_takes(value->ternary.no);
    struct f64_option n = values_numeric_literal(value);
    return !n.some || (isfinite(n.value) && n.value >= 1.0);
}

// scroll_zoom.rs:54-64
size_t scroll_zoom_most(struct ast_node_list nodes) {
    size_t total = 0;
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            total += 1;
        } else if (node->kind == AST_NODE_WHEN) {
            size_t yes = scroll_zoom_most(node->when.then);
            size_t no = scroll_zoom_most(node->when.otherwise);
            total += yes > no ? yes : no;
        } else if (node->kind == AST_NODE_MATCH) {
            size_t some = scroll_zoom_most(node->match.some.second);
            size_t none = scroll_zoom_most(node->match.none);
            total += some > none ? some : none;
        } else {
            total += 2;
        }
    }
    return total;
}

// scroll_zoom.rs:66-83
void scroll_zoom_each(struct ast_node_list nodes, void (*see)(void *context, struct ast_attr_list),
                      void *context) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            see(context, node->element.attrs);
        } else if (node->kind == AST_NODE_WHEN) {
            scroll_zoom_each(node->when.then, see, context);
            scroll_zoom_each(node->when.otherwise, see, context);
        } else if (node->kind == AST_NODE_MATCH) {
            scroll_zoom_each(node->match.some.second, see, context);
            scroll_zoom_each(node->match.none, see, context);
        }
    }
}

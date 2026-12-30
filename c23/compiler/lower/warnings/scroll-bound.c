// contract/lower/src/warnings/scroll_bound.rs
#include "../lower.h"

static enum scroll_bound_size scroll_bound_size_of_text(struct slice text);
static bool scroll_bound_vertical_insets(struct ast_attr_ref_list rows);
static bool scroll_bound_number(struct slice text);
static bool scroll_bound_content_tall(const struct scroll_bound_parent *parent, struct ast_attr_ref_list rows,
                                      bool content_min, const struct expr *least);

// scroll_bound.rs:75-86
struct scroll_bound_parent scroll_bound_parent_unknown(void) {
    return (struct scroll_bound_parent){};
}

// scroll_bound.rs:90-102
void scroll_bound_scroll_grows(struct ast_node_list view, struct style_decl_list styles,
                               struct lower_error_list *out) {
    struct u32_u32_u32_u32_tuple_set seen = {};
    // The view's roots sit in the window, whose height is definite and
    // which contains what is absolutely positioned at the root.
    struct scroll_bound_parent window = scroll_bound_parent_unknown();
    window.definite = true;
    window.bounded = true;
    window.positioned = true;
    window.unfilled = true;
    scroll_bound_walk(view, &window, styles, &seen, out);
}

// scroll_bound.rs:104-204
void scroll_bound_walk(struct ast_node_list nodes, const struct scroll_bound_parent *parent,
                       struct style_decl_list styles, struct u32_u32_u32_u32_tuple_set *seen,
                       struct lower_error_list *out) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice tag = node->element.tag;
            struct syntax_span span = node->element.span;
            struct ast_node_list children = node->element.children;
            struct ast_attr_ref_list_option rows = width_rows(node->element.attrs, styles);
            if (!rows.some) {
                struct scroll_bound_parent unknown = scroll_bound_parent_unknown();
                scroll_bound_walk(children, &unknown, styles, seen, out);
                continue;
            }
            struct ast_attr_ref_list all = rows.value;
            struct bool_option scrolls = scroll_bound_scroll_container(tag, all);
            if (scrolls.some && scrolls.value && scroll_bound_grows_unbounded(all) && parent->run_bounded) {
                EACH (wrapper, parent->wrappers)
                    if (wrapper->third)
                        scroll_bound_flag((struct syntax_span_slice_pair){wrapper->first, wrapper->second},
                                          (struct syntax_span_slice_pair){span, tag}, seen, out);
            }
            struct flex flex = scroll_bound_flex_of(all);
            struct bool_option min = scroll_bound_min_height(all);
            bool content_min = min.some && min.value;
            const struct ast_attr *least_row = width_last(all, TEXT("min-height"));
            const struct expr *least = least_row ? &least_row->value : nullptr;
            if (native_is_module_tag(tag) && scroll_bound_fills(all)) {
                struct ast_attr_ref_list rest = {};
                EACH (a, all)
                    if (!slice_is((*a)->name, "height"))
                        PUSH(&rest, *a);
                if (scroll_bound_content_tall(parent, rest, content_min, least))
                    scroll_bound_no_height(span, seen, out);
            }
            bool column = scrolls.some && !scrolls.value && scroll_bound_flex_column(tag, all);
            bool zero_min = (min.some && !min.value) || (scrolls.some && scrolls.value);
            // A route of a navigation root: iOS lays it out in its
            // controller's view (OwnersIOS.swift, `OwnerBlocks`), and the
            // web in the root. Its block is proven definite when it is a
            // sheet, or when the root's height is.
            bool keyed = width_last(all, TEXT("navigationKey")) != nullptr;
            struct bool_option route = {};
            if (parent->nav.some && keyed) {
                struct slice_option_option presentation =
                    scroll_bound_word(all, TEXT("navigationPresentation"));
                bool modal = presentation.some && presentation.value.some
                             && slice_is(presentation.value.value, "modal");
                route = (struct bool_option){true, parent->nav.value || modal};
            }
            bool definite = scroll_bound_definite(all, parent, &flex, zero_min, route);
            bool bounded = definite || scroll_bound_capped(all, parent);
            struct bool_option nav = parent->nav;
            if (!parent->nav.some && keyed)
                nav = (struct bool_option){true, definite};
            bool caps = min.some && !min.value && !(flex.content.some && flex.content.value);
            bool shrinks = flex.shrink.some && flex.shrink.value > 0.0;
            struct syntax_span_slice_bool_triple_list wrappers = {};
            bool run_bounded = false;
            if (column && scroll_bound_passes_content(all) && !caps && shrinks && min.some) {
                struct syntax_span_slice_bool_triple_list run =
                    syntax_span_slice_bool_triple_list_clone(parent->wrappers);
                bool named = parent->column && content_min;
                PUSH(&run, {span, tag, named});
                // A run's first wrapper is bounded only as a flex item:
                // in a block it is as tall as its content.
                bool above =
                    parent->wrappers.count == 0 ? parent->column && parent->bounded : parent->run_bounded;
                wrappers = run;
                run_bounded = above;
            }
            struct scroll_bound_parent next = {
                .column = column,
                .definite = definite,
                .bounded = bounded,
                .positioned = scroll_bound_positions(all) || route.some,
                .nav = nav,
                .wrappers = wrappers,
                .run_bounded = run_bounded,
                .unfilled = column && scroll_bound_content_tall(parent, all, content_min, least),
            };
            scroll_bound_walk(children, &next, styles, seen, out);
            break;
        }
        case AST_NODE_USE: {
            struct scroll_bound_parent unknown = scroll_bound_parent_unknown();
            scroll_bound_walk(node->use.children, &unknown, styles, seen, out);
            break;
        }
        default:
            EACH (list, ast_node_child_lists(node))
                scroll_bound_walk(*list, parent, styles, seen, out);
            break;
        }
    }
}

// The closure `content_tall` of `scroll_bound_walk`.
static bool scroll_bound_content_tall(const struct scroll_bound_parent *parent, struct ast_attr_ref_list rows,
                                      bool content_min, const struct expr *least) {
    return parent->unfilled && scroll_bound_passes_content(rows)
           && (content_min || (least && least->kind == EXPR_NUMBER && least->number.value == 0.0));
}

// scroll_bound.rs:217-223
enum scroll_bound_size scroll_bound_size_of(const struct expr *value) {
    switch (value->kind) {
    case EXPR_NUMBER:
        return SCROLL_BOUND_SIZE_LENGTH;
    case EXPR_STR:
        return scroll_bound_size_of_text(value->str.text);
    default:
        return SCROLL_BOUND_SIZE_OTHER;
    }
}

// Whether `text`, trimmed, is a number as Rust's `f64` parses it.
static bool scroll_bound_number(struct slice text) {
    double n;
    return slice_f64(slice_trim(text), &n);
}

// scroll_bound.rs:225-240
static enum scroll_bound_size scroll_bound_size_of_text(struct slice text) {
    static const struct slice UNITS[] = {
        TEXT("px"), TEXT("rem"), TEXT("em"),  TEXT("vh"),  TEXT("dvh"),  TEXT("svh"),  TEXT("lvh"),
        TEXT("vw"), TEXT("dvw"), TEXT("svw"), TEXT("lvw"), TEXT("vmin"), TEXT("vmax"),
    };
    struct slice v = slice_trim(text);
    struct slice rest = {};
    if (scroll_bound_number(v))
        return SCROLL_BOUND_SIZE_LENGTH;
    if (slice_strip_suffix(v, TEXT("%"), &rest) && scroll_bound_number(rest))
        return SCROLL_BOUND_SIZE_PERCENT;
    for (size_t i = 0; i < sizeof UNITS / sizeof UNITS[0]; i++)
        if (slice_strip_suffix(v, UNITS[i], &rest) && scroll_bound_number(rest))
            return SCROLL_BOUND_SIZE_LENGTH;
    return SCROLL_BOUND_SIZE_OTHER;
}

// scroll_bound.rs:242-244
enum scroll_bound_size scroll_bound_size(struct ast_attr_ref_list rows, struct slice name) {
    const struct ast_attr *a = width_last(rows, name);
    return a ? scroll_bound_size_of(&a->value) : SCROLL_BOUND_SIZE_OTHER;
}

// scroll_bound.rs:250-276
// Whether `top` and `bottom`, after `inset` and the longhands in the order written, are both
// lengths: an absolutely positioned box is then as tall as its containing block allows (CSS 2
// §10.6.4). `auto`, or a value the walk cannot read, is not.
static bool scroll_bound_vertical_insets(struct ast_attr_ref_list rows) {
    enum scroll_bound_size top = SCROLL_BOUND_SIZE_OTHER, bottom = SCROLL_BOUND_SIZE_OTHER;
    EACH (row, rows) {
        const struct ast_attr *a = *row;
        if (slice_in(a->name, "top", "inset-block-start")) {
            top = scroll_bound_size_of(&a->value);
        } else if (slice_in(a->name, "bottom", "inset-block-end")) {
            bottom = scroll_bound_size_of(&a->value);
        } else if (slice_is(a->name, "inset")) {
            if (a->value.kind == EXPR_NUMBER) {
                top = bottom = SCROLL_BOUND_SIZE_LENGTH;
            } else if (a->value.kind == EXPR_STR) {
                struct slice_list t = slice_split_whitespace(a->value.str.text);
                if (t.count == 1 || t.count == 2) {
                    // `all`, `vertical horizontal`.
                    top = bottom = scroll_bound_size_of_text(t.at[0]);
                } else if (t.count == 3 || t.count == 4) {
                    // `top horizontal bottom`, `top right bottom left`.
                    top = scroll_bound_size_of_text(t.at[0]);
                    bottom = scroll_bound_size_of_text(t.at[2]);
                } else {
                    top = bottom = SCROLL_BOUND_SIZE_OTHER;
                }
            } else {
                top = bottom = SCROLL_BOUND_SIZE_OTHER;
            }
        }
    }
    return top != SCROLL_BOUND_SIZE_OTHER && bottom != SCROLL_BOUND_SIZE_OTHER;
}

// scroll_bound.rs:282-312
bool scroll_bound_definite(struct ast_attr_ref_list rows, const struct scroll_bound_parent *parent,
                           const struct flex *flex, bool zero_min, struct bool_option route) {
    struct slice_option_option position = scroll_bound_word(rows, TEXT("position"));
    bool positioned =
        position.some && position.value.some && slice_in(position.value.value, "absolute", "fixed");
    bool in_flow =
        position.some
        && (!position.value.some || slice_in(position.value.value, "static", "relative", "sticky"));
    // An absolutely positioned box's containing block: a route's is its
    // host's; another's is its parent when the parent says it is one.
    bool block = route.some ? route.value : parent->positioned && parent->definite;
    switch (scroll_bound_size(rows, TEXT("height"))) {
    case SCROLL_BOUND_SIZE_LENGTH:
        return true;
    case SCROLL_BOUND_SIZE_PERCENT:
        return route.some ? route.value : parent->definite;
    default:
        break;
    }
    return (positioned && block && scroll_bound_vertical_insets(rows))
           // A flex item's size after flexing in a bounded column, which a
           // zero minimum keeps within it (CSS Flexbox §9.8).
           || (!route.some && parent->column && parent->bounded && in_flow && zero_min && flex->shrink.some
               && flex->shrink.value > 0.0);
}

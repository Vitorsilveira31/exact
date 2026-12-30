// contract/lower/src/warnings/scroll_bound.rs
#include "../lower.h"

static bool scroll_bound_content_basis(struct slice basis);

// `position` other than `static`, `relative` or `sticky` takes the element out of the flow.
static bool scroll_bound_not_static(const struct expr *value) {
    return !(value->kind == EXPR_STR
             && slice_in(slice_trim(value->str.text), "static", "relative", "sticky"));
}

// Whether a row of a wrapper bounds its content's height.
static bool scroll_bound_passes_bounds(const struct ast_attr *a) {
    if (slice_in(a->name, "height", "max-height"))
        return scroll_bounds_limits_height(&a->value);
    if (slice_in(a->name, "aspect-ratio", "navigationKey", "popover", "overflow", "overflow-x", "overflow-y"))
        return true;
    return slice_is(a->name, "position") && scroll_bound_not_static(&a->value);
}

// Whether a row of a flex item bounds its height, so that the item cannot grow with its content.
static bool scroll_bound_grows_bounds(const struct ast_attr *a) {
    if (slice_is(a->name, "min-height"))
        return a->value.kind == EXPR_STR && intrinsic_size_parse(a->value.str.text).some;
    if (slice_in(a->name, "height", "max-height"))
        return scroll_bounds_limits_height(&a->value);
    return slice_is(a->name, "position") && scroll_bound_not_static(&a->value);
}

// scroll_bound.rs:315-321
bool scroll_bound_capped(struct ast_attr_ref_list rows, const struct scroll_bound_parent *parent) {
    enum scroll_bound_size size = scroll_bound_size(rows, TEXT("max-height"));
    if (size == SCROLL_BOUND_SIZE_LENGTH)
        return true;
    if (size == SCROLL_BOUND_SIZE_PERCENT)
        return parent->definite;
    return false;
}

// scroll_bound.rs:325-330
bool scroll_bound_positions(struct ast_attr_ref_list rows) {
    struct slice_option_option position = scroll_bound_word(rows, TEXT("position"));
    return position.some && position.value.some
           && slice_in(position.value.value, "relative", "absolute", "fixed", "sticky");
}

// scroll_bound.rs:334-343
struct slice_option_option scroll_bound_word(struct ast_attr_ref_list rows, struct slice name) {
    const struct ast_attr *a = width_last(rows, name);
    if (!a)
        return (struct slice_option_option){true, {}};
    if (a->value.kind != EXPR_STR)
        return (struct slice_option_option){};
    return (struct slice_option_option){true, {true, slice_trim(a->value.str.text)}};
}

// scroll_bound.rs:347-362
struct bool_option scroll_bound_scroll_container(struct slice tag, struct ast_attr_ref_list rows) {
    struct slice_option_option overflow_y = scroll_bound_word(rows, TEXT("overflow-y"));
    struct slice_option_option overflow = scroll_bound_word(rows, TEXT("overflow"));
    struct slice_option_option overflow_x = scroll_bound_word(rows, TEXT("overflow-x"));
    if (!overflow_y.some || !overflow.some || !overflow_x.some)
        return (struct bool_option){};
    if (overflow_y.value.some && overflow.value.some)
        return (struct bool_option){};
    struct slice_option y = overflow_y.value;
    // `overflow: <x> <y>`.
    if (!y.some && overflow.value.some) {
        struct slice_list pieces = slice_split_whitespace(overflow.value.value);
        const struct slice *last = LAST(pieces);
        if (last)
            y = (struct slice_option){true, *last};
    }
    bool x_visible = !overflow_x.value.some || slice_is(overflow_x.value.value, "visible");
    if (y.some && slice_in(y.value, "auto", "scroll"))
        return (struct bool_option){true, true};
    if (y.some && slice_in(y.value, "hidden", "clip"))
        return (struct bool_option){true, false};
    if (!y.some && slice_is(tag, "scroll"))
        return (struct bool_option){true, true};
    // A visible y beside a scrolling x computes to `auto` (CSS Overflow 3 §3).
    bool visible_y = !y.some || slice_is(y.value, "visible");
    if (visible_y && !slice_is(tag, "scroll") && x_visible)
        return (struct bool_option){true, false};
    return (struct bool_option){};
}

// scroll_bound.rs:365-382
bool scroll_bound_flex_column(struct slice tag, struct ast_attr_ref_list rows) {
    struct slice_option_option display = scroll_bound_word(rows, TEXT("display"));
    struct slice_option_option direction = scroll_bound_word(rows, TEXT("flex-direction"));
    if (!display.some || !direction.some)
        return false;
    if (!slice_list_has(WARNINGS_BOXES, tag))
        return false;
    bool flex =
        display.value.some ? slice_in(display.value.value, "flex", "inline-flex") : slice_is(tag, "column");
    bool column =
        direction.value.some ? slice_starts(direction.value.value, TEXT("column")) : slice_is(tag, "column");
    return flex && column;
}

// scroll_bound.rs:386-397
bool scroll_bound_passes_content(struct ast_attr_ref_list rows) {
    EACH (row, rows) {
        if (scroll_bound_passes_bounds(*row))
            return false;
    }
    return true;
}

// scroll_bound.rs:401-414
struct bool_option scroll_bound_min_height(struct ast_attr_ref_list rows) {
    const struct ast_attr *a = width_last(rows, TEXT("min-height"));
    if (!a)
        return (struct bool_option){true, true};
    if (a->value.kind == EXPR_NUMBER)
        return (struct bool_option){true, false};
    if (a->value.kind != EXPR_STR)
        return (struct bool_option){};
    bool auto_keyword = slice_equal_ignore_case(slice_trim(a->value.str.text), TEXT("auto"));
    return (struct bool_option){true, auto_keyword || intrinsic_size_parse(a->value.str.text).some};
}

// scroll_bound.rs:420-434
bool scroll_bound_grows_unbounded(struct ast_attr_ref_list rows) {
    EACH (row, rows) {
        if (scroll_bound_grows_bounds(*row))
            return false;
    }
    struct flex flex = scroll_bound_flex_of(rows);
    return flex.grow.some && flex.grow.value > 0.0 && flex.shrink.some && flex.shrink.value > 0.0
           && flex.content.some && flex.content.value;
}

// scroll_bound.rs:446-482
struct flex scroll_bound_flex_of(struct ast_attr_ref_list rows) {
    struct flex f = {{true, 0.0}, {true, 1.0}, {true, true}};
    EACH (row, rows) {
        const struct ast_attr *a = *row;
        if (slice_is(a->name, "flex")) {
            struct f64_f64_slice_triple_option longhands = values_flex_longhands(&a->value);
            if (longhands.some)
                f = (struct flex){{true, longhands.value.first},
                                  {true, longhands.value.second},
                                  {true, scroll_bound_content_basis(longhands.value.third)}};
            else
                f = (struct flex){};
        } else if (slice_is(a->name, "flex-grow")) {
            f.grow = values_numeric_literal(&a->value);
        } else if (slice_is(a->name, "flex-shrink")) {
            f.shrink = values_numeric_literal(&a->value);
        } else if (slice_is(a->name, "flex-basis")) {
            f.content = a->value.kind == EXPR_STR
                            ? (struct bool_option){true, scroll_bound_content_basis(a->value.str.text)}
                            : (struct bool_option){};
        }
    }
    return f;
}

// scroll_bound.rs:485-489
bool scroll_bound_fills(struct ast_attr_ref_list rows) {
    const struct ast_attr *a = width_last(rows, TEXT("flex"));
    if (!a)
        return false;
    struct f64_f64_slice_triple_option longhands = values_flex_longhands(&a->value);
    return longhands.some && longhands.value.first > 0.0
           && slice_ends(slice_trim(longhands.value.third), TEXT("%"));
}

// A flex basis that resolves to the item's content in a parent of no definite height (CSS Flexbox
// §9.2 3: a percentage there is `content`).
// scroll_bound.rs:493-495
static bool scroll_bound_content_basis(struct slice basis) {
    struct slice trimmed = slice_trim(basis);
    return slice_in(trimmed, "auto", "content") || slice_ends(trimmed, TEXT("%"));
}

// scroll_bound.rs:498-506
void scroll_bound_no_height(struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen,
                            struct lower_error_list *out) {
    if (!u32_u32_u32_u32_tuple_set_add(
            seen, (struct u32_u32_u32_u32_tuple){span.source_id, span.line, span.col, span.end_col}))
        return;
    PUSH(out, ((struct lower_error){
                  .id = TEXT("lower-view-no-height"),
                  .message = TEXT(
                      "this module's view grows in a parent that is as tall as its content, so there is no "
                      "space to fill and nothing shows unless the module reports a size. Write a `height` in "
                      "place of `flex`, or give each box around it a height, such as `height=\"100%\"`"),
                  .span = span,
              }));
}

// scroll_bound.rs:508-535
void scroll_bound_flag(struct syntax_span_slice_pair arg0, struct syntax_span_slice_pair arg1,
                       struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out) {
    struct syntax_span wrapper = arg0.first;
    struct slice wrapper_tag = arg0.second;
    struct syntax_span scroller = arg1.first;
    struct slice tag = arg1.second;
    // A component used twice is inlined twice: one line for its source.
    if (!u32_u32_u32_u32_tuple_set_add(seen, (struct u32_u32_u32_u32_tuple){wrapper.source_id, wrapper.line,
                                                                            wrapper.col, wrapper.end_col}))
        return;
    struct slice which = scroller.source_id == wrapper.source_id
                             ? format("the `{}` at line {}", tag, scroller.line)
                             : format("the `{}`", tag);
    PUSH(out, ((struct lower_error){
                  .id = TEXT("lower-scroll-grows"),
                  .message = format(
                      "this `{}` is at least as tall as its content, so {} inside it is too and never "
                      "scrolls: a flex item's minimum height is its content's unless it scrolls itself "
                      "(CSS `min-height: auto`). Write `min-height=0` on this `{}`",
                      wrapper_tag, which, wrapper_tag),
                  .span = wrapper,
              }));
}

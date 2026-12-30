// contract/lower/src/overflow.rs
#include "lower.h"

// The Rust code passes `style_input` and `std::convert::identity` as functions; the C callback
// also takes a context.
static const struct expr *overflow_identity(void *context, const struct expr *value) {
    (void)context;
    return value;
}

static const struct expr *overflow_style_input(void *context, const struct expr *value) {
    (void)context;
    return style_syntax_style_input(value);
}

static struct ast_attr_ref_list overflow_attr_refs(struct ast_attr_list attrs) {
    struct ast_attr_ref_list refs = {};
    EACH (a, attrs)
        PUSH(&refs, a);
    return refs;
}

// A value that scrolls: `auto` or `scroll`.
static bool overflow_scrolling(struct slice_option value) {
    return value.some && slice_in(value.value, "auto", "scroll");
}

// A value that clips: `hidden` or `clip`.
static bool overflow_clipped(struct slice_option value) {
    return value.some && slice_in(value.value, "hidden", "clip");
}

// A known axis value that scrolls: anything but `visible`, `hidden` and `clip`.
static bool overflow_scrolls_text(struct slice value) {
    return !slice_in(value, "visible", "hidden", "clip");
}

// overflow.rs:22-31
void overflow_record_scroll_box(struct sites *sites, uint32_t id, const struct tag *tag,
                                struct ast_attr_list attrs) {
    if (overflow_requests_scroll(tag, attrs))
        PUSH(&sites->scroll_boxes, id);
}

// overflow.rs:33-41
bool overflow_requests_scroll(const struct tag *tag, struct ast_attr_list attrs) {
    if (tag->node_type != GENERATED_NODE_TYPE_VIEW || tag->fixed_props.count)
        return false;
    bool overflows = false;
    EACH (a, attrs)
        overflows |= slice_starts(a->name, TEXT("overflow"));
    if (!overflows)
        return false;
    struct slice_option_slice_option_pair_list cases =
        overflow_overflow_declared(overflow_attr_refs(attrs), TEXT("visible"), overflow_style_input, nullptr);
    EACH (c, cases)
        if (!overflow_scrolling(c->first) && !overflow_scrolling(c->second))
            return false;
    return true;
}

// overflow.rs:43-49
struct slice_slice_pair overflow_axes(struct slice text) {
    struct slice_list values = sides_values(text);
    struct slice x = values.count ? values.at[0] : text;
    struct slice y = values.count > 1 ? values.at[1] : x;
    return (struct slice_slice_pair){x, y};
}

static struct slice_option_list_option overflow_arms_concat(const struct expr *yes, const struct expr *no) {
    struct slice_option_list_option first = overflow_arms(yes);
    if (!first.some)
        return (struct slice_option_list_option){};
    struct slice_option_list_option second = overflow_arms(no);
    if (!second.some)
        return (struct slice_option_list_option){};
    EXTEND(&first.value, second.value);
    return first;
}

// overflow.rs:54-63
struct slice_option_list_option overflow_arms(const struct expr *e) {
    struct slice_option_list out = {};
    switch (e->kind) {
    case EXPR_STR: {
        bool blank = slice_in(slice_trim(e->str.text), "", "unset");
        PUSH(&out, ((struct slice_option){!blank, e->str.text}));
        return (struct slice_option_list_option){true, out};
    }
    case EXPR_NONE:
        PUSH(&out, ((struct slice_option){}));
        return (struct slice_option_list_option){true, out};
    case EXPR_TERNARY:
        return overflow_arms_concat(e->ternary.yes, e->ternary.no);
    case EXPR_MATCH:
        return overflow_arms_concat(e->match.some, e->match.none);
    case EXPR_LET:
        return overflow_arms(e->let.body);
    default:
        return (struct slice_option_list_option){};
    }
}

static bool overflow_contains(struct slice_option_slice_option_pair_list list,
                              struct slice_option_slice_option_pair value) {
    EACH (x, list)
        if (slice_option_slice_option_pair_equal(x, &value))
            return true;
    return false;
}

// overflow.rs:68-108
struct slice_option_slice_option_pair_list overflow_overflow_declared(
    struct ast_attr_ref_list attrs, struct slice y,
    const struct expr *(*input)(void *context, const struct expr *), void *context) {
    struct slice_option_slice_option_pair_list cases = {};
    PUSH(&cases, ((struct slice_option_slice_option_pair){{true, TEXT("visible")}, {true, y}}));
    EACH (ref, attrs) {
        const struct ast_attr *a = *ref;
        bool to_x = slice_is(a->name, "overflow") || slice_in(a->name, "overflow-x", "overflowX");
        bool to_y = slice_is(a->name, "overflow") || slice_in(a->name, "overflow-y", "overflowY");
        if (!to_x && !to_y)
            continue;
        struct slice_option_list_option parsed = overflow_arms(input(context, &a->value));
        if (!parsed.some) {
            EACH (c, cases) {
                if (to_x)
                    c->first = (struct slice_option){};
                if (to_y)
                    c->second = (struct slice_option){};
            }
            continue;
        }
        struct slice_option_slice_option_pair_list next = {};
        EACH (c, cases)
            EACH (arm, parsed.value) {
                struct slice_slice_pair axes_of =
                    arm->some ? overflow_axes(arm->value) : (struct slice_slice_pair){TEXT("visible"), y};
                struct slice_option_slice_option_pair value = {
                    to_x ? (struct slice_option){true, axes_of.first} : c->first,
                    to_y ? (struct slice_option){true, axes_of.second} : c->second,
                };
                if (!overflow_contains(next, value))
                    PUSH(&next, value);
            }
        cases = next;
    }
    return cases;
}

// A `visible` or `clip` beside an axis other than `visible` and `clip` computes to `auto` or `hidden`.
static struct slice_option overflow_computed(struct slice_option value, struct slice_option other) {
    if (value.some && other.some && slice_is(value.value, "visible")
        && !slice_in(other.value, "visible", "clip"))
        return (struct slice_option){true, TEXT("auto")};
    if (value.some && other.some && slice_is(value.value, "clip")
        && !slice_in(other.value, "visible", "clip"))
        return (struct slice_option){true, TEXT("hidden")};
    return value;
}

// overflow.rs:110-124
struct overflow_overflow overflow_overflow_of(struct ast_attr_ref_list attrs, struct slice y) {
    struct slice_option_slice_option_pair_list declared =
        overflow_overflow_declared(attrs, y, overflow_identity, nullptr);
    struct overflow_overflow out = {};
    EACH (c, declared)
        PUSH(&out.value, ((struct slice_option_slice_option_pair){overflow_computed(c->first, c->second),
                                                                  overflow_computed(c->second, c->first)}));
    return out;
}

// overflow.rs:129-136
bool overflow_overflow_may_scroll(const struct overflow_overflow *self) {
    EACH (c, self->value) {
        if (c->first.some && c->second.some) {
            if (overflow_scrolls_text(c->first.value) || overflow_scrolls_text(c->second.value))
                return true;
        } else if (c->first.some || c->second.some) {
            struct slice known = c->first.some ? c->first.value : c->second.value;
            if (!slice_in(known, "visible", "clip"))
                return true;
        }
    }
    return false;
}

// overflow.rs:140-148
struct bool_option overflow_overflow_scrolls_y(const struct overflow_overflow *self) {
    struct bool_option out = {};
    EACH (c, self->value) {
        if (!c->second.some || (!c->first.some && slice_is(c->second.value, "visible")))
            return (struct bool_option){};
        bool scrolls = overflow_scrolls_text(c->second.value);
        if (!out.some)
            out = (struct bool_option){true, scrolls};
        else if (out.value != scrolls)
            return (struct bool_option){};
    }
    return out;
}

// overflow.rs:153-158
bool overflow_overflow_may_scroll_y(const struct overflow_overflow *self) {
    EACH (c, self->value)
        if (!c->second.some || overflow_scrolls_text(c->second.value))
            return true;
    return false;
}

// overflow.rs:162-168
bool overflow_overflow_clipped_vertical(const struct overflow_overflow *self) {
    if (!self->value.count)
        return false;
    EACH (c, self->value)
        if (!overflow_clipped(c->first) || !overflow_scrolling(c->second))
            return false;
    return true;
}

// overflow.rs:171-177
bool overflow_overflow_clipped_horizontal(const struct overflow_overflow *self) {
    if (!self->value.count)
        return false;
    EACH (c, self->value)
        if (!overflow_scrolling(c->first) || !overflow_clipped(c->second))
            return false;
    return true;
}

// overflow.rs:181-214
bool overflow_check_clip_margin(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    struct slice name = TEXT("-exact-scroll-clip-margin");
    const struct ast_attr *margin = nullptr;
    EACH (a, attrs)
        if (slice_equal(a->name, name)) {
            margin = a;
            break;
        }
    if (!margin)
        return true;
    struct overflow_overflow overflow = overflow_overflow_of(overflow_attr_refs(attrs), TEXT("scroll"));
    if (!slice_is(tag, "scroll")
        || (!overflow_overflow_clipped_horizontal(&overflow)
            && !overflow_overflow_clipped_vertical(&overflow)))
        return error_err(
            TEXT("lower-attr-tag"),
            format("`{}` goes on a `scroll` that moves along one axis. For a shelf of cards write "
                   "`scroll overflow-x=\"scroll\" overflow-y=\"hidden\" {}=8`",
                   name, name),
            margin->span, error);
    // A host may leave out what is more than 64 pixels past the edges of a scroller.
    struct f64_option length = expr_numeric_literal(&margin->value);
    if (!(length.some && length.value >= 0. && length.value <= 64.))
        return error_err(TEXT("lower-attr-value"),
                         format("`{}` takes a literal length from 0 to 64 pixels, such as 8", name),
                         margin->span, error);
    EACH (a, attrs)
        if (slice_starts(a->name, TEXT("border-")) && slice_ends(a->name, TEXT("radius")))
            return error_err(
                TEXT("lower-attr-value"),
                format("`{}` cuts the content of a `scroll` at its round corners, so `{}` cannot "
                       "show what is past them. Put the corners on a box around the `scroll`",
                       a->name, name),
                a->span, error);
    return true;
}

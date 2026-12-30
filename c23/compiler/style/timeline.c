// kernel/style/src/timeline.rs
#include "style.h"

thread_local struct timeline_grammar_option TIMELINE_LINKED = {};
static const struct slice_slice_pair CLOCK_FUNCTION = {TEXT("-exact-clock("), TEXT("exact LLP 1055.002")};

static struct slice_option timeline_clock_name(struct slice token);
static struct slice_option timeline_dashed_str(struct slice token);

// timeline.rs:71-80
void timeline_link(void) {
    if (TIMELINE_LINKED.some)
        return;
    TIMELINE_LINKED = (struct timeline_grammar_option){
        true,
        {
            .drag = drag_timeline_parse_text,
            .timeline = animation_timeline_parse_text,
            .range = animation_range_parse_text,
            .scope = timeline_scope_parse_text,
            .name = timeline_name_parse_text,
            .inset = view_timeline_inset_parse_text,
        },
    };
}

// timeline.rs:106-117
// `-exact-clock(<ident>)`'s ident: a Contract name, `[A-Za-z_][A-Za-z0-9_-]*`.
static struct slice_option timeline_clock_name(struct slice token) {
    struct slice rest = {};
    if (!slice_strip_prefix(token, CLOCK_FUNCTION.first, &rest))
        return (struct slice_option){};
    struct slice inner = {};
    if (!slice_strip_suffix(rest, TEXT(")"), &inner))
        return (struct slice_option){};
    struct slice name = slice_trim(inner);
    if (!name.length)
        return (struct slice_option){};
    uint32_t first = (unsigned char)name.at[0];
    if (!(is_ascii_letter(first) || first == '_'))
        return (struct slice_option){};
    for (uint32_t i = 1; i < name.length; i++) {
        uint32_t c = (unsigned char)name.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '_' || c == '-'))
            return (struct slice_option){};
    }
    return (struct slice_option){true, name};
}

// timeline.rs:119-126
static struct slice_option timeline_dashed_str(struct slice token) {
    struct slice rest = {};
    if (!slice_strip_prefix(token, TEXT("--"), &rest) || !rest.length)
        return (struct slice_option){};
    for (uint32_t i = 0; i < rest.length; i++) {
        uint32_t c = (unsigned char)rest.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '-' || c == '_'))
            return (struct slice_option){};
    }
    return (struct slice_option){true, token};
}

// timeline.rs:128-130
struct slice_option timeline_dashed(struct slice token) {
    return timeline_dashed_str(token);
}

// timeline.rs:135-137
struct drag_timeline_option drag_timeline_parse(struct slice css) {
    if (!TIMELINE_LINKED.some)
        return (struct drag_timeline_option){};
    return TIMELINE_LINKED.value.drag(css);
}

// timeline.rs:139-156
struct drag_timeline_option drag_timeline_parse_text(struct slice css) {
    struct slice_list tokens = slice_split_ascii_whitespace(css);
    if (!tokens.count)
        return (struct drag_timeline_option){};
    struct slice first = tokens.at[0];
    if (slice_equal_ignore_case(first, TEXT("none")))
        return tokens.count == 1 ? (struct drag_timeline_option){true, drag_timeline_default()}
                                 : (struct drag_timeline_option){};
    struct slice_option name = timeline_dashed_str(first);
    if (!name.some)
        return (struct drag_timeline_option){};
    enum style_timeline_axis axis = STYLE_TIMELINE_AXIS_Y;
    if (tokens.count > 1) {
        struct slice a = tokens.at[1];
        if (slice_equal_ignore_case(a, TEXT("y")) || slice_equal_ignore_case(a, TEXT("block")))
            axis = STYLE_TIMELINE_AXIS_Y;
        else if (slice_equal_ignore_case(a, TEXT("x")) || slice_equal_ignore_case(a, TEXT("inline")))
            axis = STYLE_TIMELINE_AXIS_X;
        else
            return (struct drag_timeline_option){};
    }
    if (tokens.count > 2)
        return (struct drag_timeline_option){};
    return (struct drag_timeline_option){true, {name, axis}};
}

// timeline.rs:176-178
struct animation_timeline_option animation_timeline_parse(struct slice css) {
    if (!TIMELINE_LINKED.some)
        return (struct animation_timeline_option){};
    return TIMELINE_LINKED.value.timeline(css);
}

// timeline.rs:180-192
struct animation_timeline_option animation_timeline_parse_text(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_equal_ignore_case(t, TEXT("auto")))
        return (struct animation_timeline_option){true, {}};
    struct slice_option clock = timeline_clock_name(t);
    if (clock.some) {
        struct slice text = format("-exact-clock({})", clock.value);
        return (struct animation_timeline_option){true, {(struct slice_option){true, text}}};
    }
    struct anonymous_option anonymous = anonymous_parse(t);
    if (anonymous.some) {
        struct slice text = anonymous_css(&anonymous.value);
        return (struct animation_timeline_option){true, {(struct slice_option){true, text}}};
    }
    struct slice_option name = timeline_dashed(t);
    if (!name.some)
        return (struct animation_timeline_option){};
    return (struct animation_timeline_option){true, {name}};
}

// timeline.rs:195-197
struct slice_option animation_timeline_name(const struct animation_timeline *self) {
    if (!self->value.some || !slice_starts(self->value.value, TEXT("--")))
        return (struct slice_option){};
    return self->value;
}

// timeline.rs:200-205
struct anonymous_option animation_timeline_anonymous(const struct animation_timeline *self) {
    if (!self->value.some || !slice_ends(self->value.value, TEXT(")"))
        || slice_starts(self->value.value, TEXT("-")))
        return (struct anonymous_option){};
    return anonymous_parse(self->value.value);
}

// timeline.rs:208-210
struct slice_option animation_timeline_clock(const struct animation_timeline *self) {
    if (!self->value.some)
        return (struct slice_option){};
    return timeline_clock_name(self->value.value);
}

// timeline.rs:235-237
struct timeline_scope_option timeline_scope_parse(struct slice css) {
    if (!TIMELINE_LINKED.some)
        return (struct timeline_scope_option){};
    return TIMELINE_LINKED.value.scope(css);
}

// timeline.rs:239-256
struct timeline_scope_option timeline_scope_parse_text(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_equal_ignore_case(t, TEXT("none")))
        return (struct timeline_scope_option){true, {.kind = TIMELINE_SCOPE_NONE}};
    if (slice_equal_ignore_case(t, TEXT("all")))
        return (struct timeline_scope_option){true, {.kind = TIMELINE_SCOPE_ALL}};
    struct builder names = {};
    EACH (piece, slice_split(t, TEXT(","))) {
        struct slice_option valid = timeline_dashed_str(slice_trim(*piece));
        if (!valid.some)
            return (struct timeline_scope_option){};
        if (names.length)
            put(&names, TEXT(", "));
        put(&names, valid.value);
    }
    return (struct timeline_scope_option){true, {.kind = TIMELINE_SCOPE_NAMES, .names = built(&names)}};
}

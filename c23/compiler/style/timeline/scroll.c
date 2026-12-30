// kernel/style/src/timeline/scroll.rs
#include "../style.h"

static struct range_offset_option_option scroll_inset_side(struct slice token);

// scroll.rs:19-21
struct timeline_name_option timeline_name_parse(struct slice css) {
    if (!TIMELINE_LINKED.some)
        return (struct timeline_name_option){};
    return TIMELINE_LINKED.value.name(css);
}

// scroll.rs:23-29
struct timeline_name_option timeline_name_parse_text(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_equal_ignore_case(t, TEXT("none")))
        return (struct timeline_name_option){true, {}};
    struct slice_option name = timeline_dashed(t);
    if (!name.some)
        return (struct timeline_name_option){};
    return (struct timeline_name_option){true, {name}};
}

// scroll.rs:46-48
struct view_timeline_inset_option view_timeline_inset_parse(struct slice css) {
    if (!TIMELINE_LINKED.some)
        return (struct view_timeline_inset_option){};
    return TIMELINE_LINKED.value.inset(css);
}

// scroll.rs:50-59
struct view_timeline_inset_option view_timeline_inset_parse_text(struct slice css) {
    struct range_offset_option sides[2] = {};
    uint32_t count = 0;
    struct slice_list words = slice_split_ascii_whitespace(css);
    EACH (word, words) {
        if (count == 2)
            return (struct view_timeline_inset_option){};
        struct range_offset_option_option side = scroll_inset_side(*word);
        if (!side.some)
            return (struct view_timeline_inset_option){};
        sides[count++] = side.value;
    }
    struct view_timeline_inset inset = {};
    if (count == 1) {
        inset.value.at[0] = sides[0];
        inset.value.at[1] = sides[0];
    } else if (count == 2) {
        inset.value.at[0] = sides[0];
        inset.value.at[1] = sides[1];
    } else {
        return (struct view_timeline_inset_option){};
    }
    return (struct view_timeline_inset_option){true, inset};
}

// A side as CSS writes it: `auto`, or the offset.
static struct slice scroll_side_css(struct range_offset_option side) {
    if (!side.some)
        return TEXT("auto");
    struct builder out = {};
    range_offset_write(side.value, &out);
    return built(&out);
}

// scroll.rs:62-77
struct slice view_timeline_inset_css(const struct view_timeline_inset *self) {
    struct range_offset_option start = self->value.at[0];
    struct range_offset_option end = self->value.at[1];
    if (range_offset_option_equal(start, end))
        return scroll_side_css(start);
    return format("{} {}", scroll_side_css(start), scroll_side_css(end));
}

// `auto`, or a `<length-percentage>`; the outer `None` is neither.
static struct range_offset_option_option scroll_inset_side(struct slice token) {
    if (slice_equal_ignore_case(token, TEXT("auto")))
        return (struct range_offset_option_option){true, {}};
    struct range_offset_option offset = range_offset_parse(token);
    if (!offset.some)
        return (struct range_offset_option_option){};
    return (struct range_offset_option_option){true, offset};
}

// The axis whose name is `word`, in any ASCII case.
static bool scroll_axis_of(struct slice word, enum timeline_axis *axis) {
    EACH (candidate, TIMELINE_AXIS_ALL) {
        if (slice_equal_ignore_case(timeline_axis_name(*candidate), word)) {
            *axis = *candidate;
            return true;
        }
    }
    return false;
}

// scroll.rs:129-202
struct anonymous_option anonymous_parse(struct slice css) {
    struct slice t = slice_trim(css);
    uint32_t open = slice_find(t, TEXT("("), 0);
    if (open == NONE)
        return (struct anonymous_option){};
    struct slice args = {};
    if (!slice_strip_suffix(slice_from(t, open + 1), TEXT(")"), &args))
        return (struct anonymous_option){};
    struct slice function = slice_trim_end(slice_to(t, open));
    struct slice words[3] = {};
    uint32_t wlen = 0;
    struct slice_list word_list = slice_split_ascii_whitespace(args);
    EACH (word, word_list) {
        if (wlen == 3)
            return (struct anonymous_option){};
        words[wlen++] = *word;
    }
    if (slice_equal_ignore_case(function, TEXT("scroll"))) {
        bool scroller_set = false;
        bool axis_set = false;
        enum scroller scroller = SCROLLER_NEAREST;
        enum timeline_axis axis = TIMELINE_AXIS_BLOCK;
        for (uint32_t i = 0; i < wlen; i++) {
            struct slice w = words[i];
            bool named = true;
            enum scroller s = SCROLLER_NEAREST;
            if (slice_equal_ignore_case(w, TEXT("nearest")))
                s = SCROLLER_NEAREST;
            else if (slice_equal_ignore_case(w, TEXT("root")))
                s = SCROLLER_ROOT;
            else if (slice_equal_ignore_case(w, TEXT("self")))
                s = SCROLLER_ITSELF;
            else
                named = false;
            enum timeline_axis a = TIMELINE_AXIS_BLOCK;
            bool is_axis = scroll_axis_of(w, &a);
            if (named && !scroller_set) {
                scroller = s;
                scroller_set = true;
            } else if (!named && is_axis && !axis_set) {
                axis = a;
                axis_set = true;
            } else {
                return (struct anonymous_option){};
            }
        }
        return (struct anonymous_option){
            true, {.kind = ANONYMOUS_SCROLL, .scroll = {.scroller = scroller, .axis = axis}}};
    }
    if (!slice_equal_ignore_case(function, TEXT("view")))
        return (struct anonymous_option){};
    // `<axis> || <inset>`: the axis on either side of one or two insets.
    enum timeline_axis axis = TIMELINE_AXIS_BLOCK;
    bool axis_set = false;
    struct range_offset_option sides[2] = {};
    uint32_t slen = 0;
    for (uint32_t i = 0; i < wlen; i++) {
        enum timeline_axis a = TIMELINE_AXIS_BLOCK;
        if (scroll_axis_of(words[i], &a)) {
            if (axis_set || (i != 0 && i != wlen - 1))
                return (struct anonymous_option){};
            axis = a;
            axis_set = true;
        } else {
            if (slen == 2)
                return (struct anonymous_option){};
            struct range_offset_option_option side = scroll_inset_side(words[i]);
            if (!side.some)
                return (struct anonymous_option){};
            sides[slen++] = side.value;
        }
    }
    struct view_timeline_inset inset = {};
    if (slen == 1) {
        inset.value.at[0] = sides[0];
        inset.value.at[1] = sides[0];
    } else if (slen == 2) {
        inset.value.at[0] = sides[0];
        inset.value.at[1] = sides[1];
    }
    return (struct anonymous_option){true, {.kind = ANONYMOUS_VIEW, .view = {.axis = axis, .inset = inset}}};
}

// scroll.rs:206-248
struct slice anonymous_css(const struct anonymous *self) {
    struct builder out = {};
    if (self->kind == ANONYMOUS_SCROLL) {
        put(&out, TEXT("scroll("));
        bool need_space = false;
        switch (self->scroll.scroller) {
        case SCROLLER_NEAREST:
            break;
        case SCROLLER_ROOT:
            put(&out, TEXT("root"));
            need_space = true;
            break;
        case SCROLLER_ITSELF:
            put(&out, TEXT("self"));
            need_space = true;
            break;
        }
        if (self->scroll.axis != TIMELINE_AXIS_BLOCK) {
            if (need_space)
                put_byte(&out, ' ');
            put(&out, timeline_axis_name(self->scroll.axis));
        }
        put_byte(&out, ')');
    } else {
        put(&out, TEXT("view("));
        bool need_space = false;
        if (self->view.axis != TIMELINE_AXIS_BLOCK) {
            put(&out, timeline_axis_name(self->view.axis));
            need_space = true;
        }
        if (!view_timeline_inset_equal(&self->view.inset, &(struct view_timeline_inset){})) {
            if (need_space)
                put_byte(&out, ' ');
            put(&out, view_timeline_inset_css(&self->view.inset));
        }
        put_byte(&out, ')');
    }
    return built(&out);
}

// scroll.rs:253-255
bool scroll_reads_x(enum timeline_axis axis) {
    return axis == TIMELINE_AXIS_INLINE || axis == TIMELINE_AXIS_X;
}

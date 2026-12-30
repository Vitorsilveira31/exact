// kernel/style/src/timeline/range.rs
#include "../style.h"

static const struct slice_range_name_pair RANGE_NAME_NAMES_1[] = {
    {TEXT("cover"), RANGE_NAME_COVER},
    {TEXT("contain"), RANGE_NAME_CONTAIN},
    {TEXT("entry"), RANGE_NAME_ENTRY},
    {TEXT("exit"), RANGE_NAME_EXIT},
    {TEXT("entry-crossing"), RANGE_NAME_ENTRY_CROSSING},
    {TEXT("exit-crossing"), RANGE_NAME_EXIT_CROSSING},
};
const struct slice_range_name_pair_list RANGE_NAME_NAMES = {(void *)RANGE_NAME_NAMES_1, 6, 0};
const struct range_edge RANGE_EDGE_START = {.name = {},
                                            .offset = {.kind = RANGE_OFFSET_PERCENT, .percent = 0.0f}};
const struct range_edge RANGE_EDGE_END = {.name = {},
                                          .offset = {.kind = RANGE_OFFSET_PERCENT, .percent = 100.0f}};

// range.rs:26-37
struct range_offset_option range_offset_parse(struct slice token) {
    struct slice n = token;
    bool percent = slice_strip_suffix(token, TEXT("%"), &n);
    if (!percent) {
        struct slice_option stripped = word_strip_unit(token, TEXT("px"));
        n = stripped.some ? stripped.value : token;
    }
    struct f32_option v = num_css_f32(n);
    if (!v.some)
        return (struct range_offset_option){};
    struct range_offset offset = {};
    if (percent)
        offset = (struct range_offset){.kind = RANGE_OFFSET_PERCENT, .percent = v.value};
    else
        offset = (struct range_offset){.kind = RANGE_OFFSET_PX, .px = v.value};
    return (struct range_offset_option){true, offset};
}

// range.rs:47-52
void range_offset_write(struct range_offset self, struct builder *out) {
    if (self.kind == RANGE_OFFSET_PX) {
        shortest32_put(out, (struct shortest32){self.px});
        put(out, TEXT("px"));
    } else {
        shortest32_put(out, (struct shortest32){self.percent});
        put(out, TEXT("%"));
    }
}

// range.rs:92-96
struct range_name_option range_name_parse(struct slice token) {
    EACH (pair, RANGE_NAME_NAMES)
        if (slice_equal_ignore_case(token, pair->first))
            return (struct range_name_option){true, pair->second};
    return (struct range_name_option){};
}

// range.rs:163-165
struct animation_range_option animation_range_parse(struct slice css) {
    if (!TIMELINE_LINKED.some)
        return (struct animation_range_option){};
    return TIMELINE_LINKED.value.range(css);
}

// range.rs:167-232
struct animation_range_option animation_range_parse_text(struct slice css) {
    struct slice_list words = slice_split_ascii_whitespace(css);
    struct slice tokens[4] = {};
    uint32_t tlen = 0;
    EACH (word, words) {
        if (tlen == 4)
            return (struct animation_range_option){};
        tokens[tlen++] = *word;
    }
    struct range_edge edges[2] = {RANGE_EDGE_START, RANGE_EDGE_START};
    uint32_t elen = 0;
    uint32_t i = 0;
    while (i < tlen) {
        if (elen == 2)
            return (struct animation_range_option){};
        struct slice token = tokens[i];
        i++;
        struct range_edge whole = elen == 0 ? RANGE_EDGE_START : RANGE_EDGE_END;
        struct range_name_option name = range_name_parse(token);
        struct range_edge edge = {};
        if (slice_equal_ignore_case(token, TEXT("normal"))) {
            edge = whole;
        } else if (name.some) {
            struct range_offset offset = whole.offset;
            if (i < tlen) {
                struct range_offset_option parsed = range_offset_parse(tokens[i]);
                if (parsed.some) {
                    i++;
                    offset = parsed.value;
                }
            }
            edge = (struct range_edge){.name = name, .offset = offset};
        } else {
            struct range_offset_option offset = range_offset_parse(token);
            if (!offset.some)
                return (struct animation_range_option){};
            edge = (struct range_edge){.offset = offset.value};
        }
        edges[elen] = edge;
        elen++;
    }
    struct range_edge_x2 ends = {};
    if (elen == 1) {
        // A lone start ends at its range's 100%, or at `normal`.
        if (range_edge_equal(edges[0], RANGE_EDGE_START))
            return (struct animation_range_option){true, {}};
        ends.at[0] = edges[0];
        ends.at[1] = (struct range_edge){.name = edges[0].name,
                                         .offset = {.kind = RANGE_OFFSET_PERCENT, .percent = 100.0f}};
    } else if (elen == 2) {
        if (range_edge_equal(edges[0], RANGE_EDGE_START) && range_edge_equal(edges[1], RANGE_EDGE_END))
            return (struct animation_range_option){true, {}};
        ends.at[0] = edges[0];
        ends.at[1] = edges[1];
    } else {
        return (struct animation_range_option){};
    }
    return (struct animation_range_option){true, {(struct range_edge_x2_option){true, ends}}};
}
